#include "nexus_whdload.h"
#include "nexus_lang.h"
#include "whdload.h"

#include <curl/curl.h>
#include <archive.h>
#include <archive_entry.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

extern "C" int nexus_net_ensure_init(void);

#define NEXUS_URL_WHDLOAD "https://whdload.de/whdload/WHDLoad_usr.lha"
#define NEXUS_URL_SKICK "https://aminet.net/util/boot/skick346.lha"
#define NEXUS_URL_OPENKICK_API "https://api.github.com/repos/lainejones/OpenKick/releases/latest"
#define NEXUS_URL_OPENKICK_REL "https://github.com/lainejones/OpenKick/releases/latest"
#define NEXUS_URL_OPENKICK "https://github.com/lainejones/OpenKick/releases/download/v1.0.4/OpenKick-1.0.4.zip"
#define NEXUS_THUMB_BASE "https://raw.githubusercontent.com/libretro-thumbnails/Commodore_-_Amiga/master"

struct DlState {
    FILE *fp;
    NexusProgressCb cb;
    volatile int *cancel;
    void *user;
    const char *stage;
    int last_pct;
};

static size_t dl_write_cb(void *ptr, size_t size, size_t nmemb, void *stream)
{
    DlState *st = (DlState *)stream;
    if (st->cancel && *st->cancel)
        return 0;
    return fwrite(ptr, size, nmemb, st->fp);
}

static int dl_prog_cb(void *clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow)
{
    (void)ultotal;
    (void)ulnow;
    DlState *st = (DlState *)clientp;
    if (st->cancel && *st->cancel)
        return 1;
    if (st->cb) {
        int done_kb = (int)(dlnow / 1024);
        int tot_kb = (int)(dltotal / 1024);
        int pct = (dltotal > 0) ? (int)((dlnow * 100) / dltotal) : 0;
        if (pct != st->last_pct || (done_kb % 64) == 0) {
            st->last_pct = pct;
            st->cb(st->stage, done_kb, tot_kb, pct, st->user);
        }
    }
    return 0;
}

static int download_url_to_file(const char *url, const char *dest, const char *stage, NexusProgressCb cb, volatile int *cancel, void *user)
{
    if (!nexus_net_ensure_init())
        return 0;
    FILE *fp = fopen(dest, "wb");
    if (!fp)
        return 0;

    CURL *curl = curl_easy_init();
    if (!curl) {
        fclose(fp);
        sceIoRemove(dest);
        return 0;
    }

    DlState st;
    st.fp = fp;
    st.cb = cb;
    st.cancel = cancel;
    st.user = user;
    st.stage = stage;
    st.last_pct = -1;

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "AmigaNexus/1.07 (PSVita)");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, dl_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &st);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, dl_prog_cb);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &st);

    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_easy_cleanup(curl);
    fclose(fp);

    if (res != CURLE_OK || http_code < 200 || http_code >= 300 || (cancel && *cancel)) {
        sceIoRemove(dest);
        return 0;
    }
    return 1;
}

static void parent_dir_of(const char *path, char *out, size_t out_sz)
{
    snprintf(out, out_sz, "%s", path);
    char *slash = strrchr(out, '/');
    if (slash)
        *slash = '\0';
}

static int copy_file_simple(const char *src, const char *dst)
{
    FILE *in = fopen(src, "rb");
    if (!in)
        return 0;
    char pdir[NEXUS_MAX_PATH];
    parent_dir_of(dst, pdir, sizeof(pdir));
    nexus_mkdir_p(pdir);
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return 0;
    }
    unsigned char buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        fwrite(buf, 1, n, out);
    fclose(in);
    fclose(out);
    return 1;
}

int nexus_whdload_extract_archive(const char *archive_path, const char *dest_dir, NexusProgressCb cb, volatile int *cancel_flag, void *user)
{
    nexus_mkdir_p(dest_dir);
    struct archive *a = archive_read_new();
    archive_read_support_filter_all(a);
    archive_read_support_format_all(a);
    if (archive_read_open_filename(a, archive_path, 32768) != ARCHIVE_OK) {
        archive_read_free(a);
        return 0;
    }

    SceIoStat arc_stat;
    int64_t total_arch_bytes = (sceIoGetstat(archive_path, &arc_stat) >= 0) ? (int64_t)arc_stat.st_size : 0;
    int last_pct = -1;
    if (cb)
        cb(nexus_tr(STR_WHD_EXTRACTING), 0, (int)(total_arch_bytes / 1024), 0, user);

    struct archive_entry *entry;
    int files_done = 0;
    int ok = 1;
    while (archive_read_next_header(a, &entry) == ARCHIVE_OK) {
        if (cancel_flag && *cancel_flag) {
            ok = 0;
            break;
        }
        const char *name = archive_entry_pathname(entry);
        if (!name || !name[0])
            continue;
        if (strstr(name, ".."))
            continue;
        char full[NEXUS_MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", dest_dir, name);
        for (char *p = full; *p; p++) {
            if (*p == '\\')
                *p = '/';
        }
        mode_t mode = archive_entry_filetype(entry);
        size_t nlen = strlen(name);
        if (mode == AE_IFDIR || (nlen > 0 && (name[nlen - 1] == '/' || name[nlen - 1] == '\\'))) {
            nexus_mkdir_p(full);
            continue;
        }
        if (mode == AE_IFLNK || (mode != 0 && mode != AE_IFREG))
            continue;
        char pdir[NEXUS_MAX_PATH];
        parent_dir_of(full, pdir, sizeof(pdir));
        nexus_mkdir_p(pdir);
        FILE *fp = fopen(full, "wb");
        if (!fp)
            continue;
        const void *buff;
        size_t size;
        la_int64_t offset;
        while (archive_read_data_block(a, &buff, &size, &offset) == ARCHIVE_OK) {
            if (cancel_flag && *cancel_flag) {
                ok = 0;
                break;
            }
            fwrite(buff, 1, size, fp);
        }
        fclose(fp);
        files_done++;
        if (cb) {
            la_int64_t read_bytes = archive_filter_bytes(a, -1);
            int done_kb = (int)(read_bytes / 1024);
            int total_kb = (int)(total_arch_bytes / 1024);
            int pct = (total_arch_bytes > 0) ? (int)((read_bytes * 100) / total_arch_bytes) : ((files_done * 3) % 95);
            if (pct < 1) pct = 1;
            if (pct > 99) pct = 99;
            if (pct != last_pct || (files_done % 12) == 0) {
                last_pct = pct;
                cb(nexus_tr(STR_WHD_EXTRACTING), done_kb, total_kb > 0 ? total_kb : files_done, pct, user);
            }
        }
        if (!ok)
            break;
    }

    archive_read_close(a);
    archive_read_free(a);
    if (ok && files_done > 0 && cb) {
        int total_kb = (int)(total_arch_bytes / 1024);
        cb(nexus_tr(STR_WHD_EXTRACTING), total_kb, total_kb, 100, user);
    }
    return ok && files_done > 0;
}

static void find_and_copy_file_recursive(const char *dir, const char *target_name, const char *dest_path, int depth)
{
    if (depth > 4 || nexus_file_exists(dest_path))
        return;
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return;
    SceIoDirent ent;
    memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] == '.') {
            memset(&ent, 0, sizeof(ent));
            continue;
        }
        char full[NEXUS_MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", dir, ent.d_name);
        if (SCE_S_ISDIR(ent.d_stat.st_mode)) {
            find_and_copy_file_recursive(full, target_name, dest_path, depth + 1);
        } else if (!strcasecmp(ent.d_name, target_name)) {
            copy_file_simple(full, dest_path);
            break;
        }
        memset(&ent, 0, sizeof(ent));
    }
    sceIoDclose(dfd);
}

static void copy_rtb_recursive(const char *dir, const char *dest_dir, int depth)
{
    if (depth > 4)
        return;
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return;
    SceIoDirent ent;
    memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] == '.') {
            memset(&ent, 0, sizeof(ent));
            continue;
        }
        char full[NEXUS_MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", dir, ent.d_name);
        if (SCE_S_ISDIR(ent.d_stat.st_mode)) {
            copy_rtb_recursive(full, dest_dir, depth + 1);
        } else {
            size_t l = strlen(ent.d_name);
            if (l > 4 && (!strcasecmp(ent.d_name + l - 4, ".RTB") || !strcasecmp(ent.d_name + l - 4, ".PAT"))) {
                char dst[NEXUS_MAX_PATH];
                snprintf(dst, sizeof(dst), "%s/%s", dest_dir, ent.d_name);
                copy_file_simple(full, dst);
            }
        }
        memset(&ent, 0, sizeof(ent));
    }
    sceIoDclose(dfd);
}

static void write_whdload_base_files(void)
{
    nexus_mkdir_p(NEXUS_WHD_SYS_DIR "/C");
    nexus_mkdir_p(NEXUS_WHD_SYS_DIR "/S");
    nexus_mkdir_p(NEXUS_WHD_SYS_DIR "/T");
    nexus_mkdir_p(NEXUS_WHD_SYS_DIR "/ENV");
    nexus_mkdir_p(NEXUS_WHD_SYS_DIR "/Devs/Kickstarts");
    FILE *pf = fopen(NEXUS_WHD_SYS_DIR "/S/WHDLoad.prefs", "w");
    if (pf) {
        fprintf(pf, "ButtonWait\n");
        fprintf(pf, "CoreDumpPath=T:\n");
        fprintf(pf, "NoNetwork\n");
        fprintf(pf, "NoWriteCache\n");
        fprintf(pf, "NoFilter\n");
        fprintf(pf, "SavePath=WHDSaves:\n");
        fprintf(pf, "ReadDelay=0\n");
        fprintf(pf, "WriteDelay=50\n");
        fprintf(pf, "ConfigDelay=0\n");
        fprintf(pf, "SplashDelay=0\n");
        fclose(pf);
    }
}

int nexus_whdload_has_sys(void)
{
    return whd_installed(NEXUS_ROOT_DIR) ? 1 : 0;
}

int nexus_whdload_has_skick(void)
{
    return nexus_file_exists(NEXUS_WHD_SYS_DIR "/Devs/Kickstarts/kick34005.A500.RTB") ||
           nexus_file_exists(NEXUS_WHD_SYS_DIR "/Devs/Kickstarts/kick40068.A1200.RTB");
}

int nexus_whdload_has_openkick(void)
{
    if (nexus_file_exists(NEXUS_KICK_DIR "/OpenKick-a500.rom") ||
        nexus_file_exists(NEXUS_KICK_DIR "/OpenKick-a1200.rom"))
        return 1;
    for (int i = 0; i < g_nexus_kick_count; i++) {
        char lo[128];
        size_t j = 0;
        for (; g_nexus_kicks[i].filename[j] && j + 1 < sizeof(lo); j++)
            lo[j] = (char)tolower((unsigned char)g_nexus_kicks[i].filename[j]);
        lo[j] = '\0';
        if (strstr(lo, "openkick"))
            return 1;
    }
    return 0;
}

static void copy_openkick_files_recursive(const char *dir, int depth)
{
    if (depth > 3)
        return;
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return;
    SceIoDirent ent;
    memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] == '.') {
            memset(&ent, 0, sizeof(ent));
            continue;
        }
        char full[NEXUS_MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", dir, ent.d_name);
        if (SCE_S_ISDIR(ent.d_stat.st_mode)) {
            copy_openkick_files_recursive(full, depth + 1);
        } else {
            size_t l = strlen(ent.d_name);
            char dst[NEXUS_MAX_PATH] = {0};
            if (l > 4 && !strcasecmp(ent.d_name + l - 4, ".rom"))
                snprintf(dst, sizeof(dst), "%s/%s", NEXUS_KICK_DIR, ent.d_name);
            else if (!strcasecmp(ent.d_name, "README.txt"))
                snprintf(dst, sizeof(dst), "%s/OpenKick-README.txt", NEXUS_KICK_DIR);
            else if (!strcasecmp(ent.d_name, "LICENSE-GPL-3.0.txt") || !strcasecmp(ent.d_name, "LICENSE-MPL-2.0.txt"))
                snprintf(dst, sizeof(dst), "%s/OpenKick-%s", NEXUS_KICK_DIR, ent.d_name);
            if (dst[0])
                copy_file_simple(full, dst);
        }
        memset(&ent, 0, sizeof(ent));
    }
    sceIoDclose(dfd);
}

static size_t dl_discard_cb(void *ptr, size_t size, size_t nmemb, void *stream)
{
    (void)ptr;
    (void)stream;
    return size * nmemb;
}

static int resolve_openkick_latest_url(char *out_url, size_t out_sz, volatile int *cancel_flag)
{
    snprintf(out_url, out_sz, "%s", NEXUS_URL_OPENKICK);
    if (!nexus_net_ensure_init() || (cancel_flag && *cancel_flag))
        return 0;

    const char *tmp_json = NEXUS_WHD_CACHE_DIR "/_openkick_rel.json";
    if (download_url_to_file(NEXUS_URL_OPENKICK_API, tmp_json, nexus_tr(STR_WHD_DOWNLOADING), NULL, cancel_flag, NULL)) {
        FILE *f = fopen(tmp_json, "rb");
        if (f) {
            fseek(f, 0, SEEK_END);
            long fsz = ftell(f);
            fseek(f, 0, SEEK_SET);
            if (fsz > 0 && fsz < 524288) {
                char *buf = (char *)malloc((size_t)fsz + 1);
                if (buf) {
                    size_t n = fread(buf, 1, (size_t)fsz, f);
                    buf[n] = '\0';
                    const char *p = buf;
                    while ((p = strstr(p, "\"browser_download_url\"")) != NULL) {
                        p += 22;
                        while (*p && (*p == ' ' || *p == ':' || *p == '\t'))
                            p++;
                        if (*p == '"') {
                            p++;
                            const char *q = strchr(p, '"');
                            if (q && (size_t)(q - p) > 4 && (size_t)(q - p) < out_sz) {
                                size_t ulen = (size_t)(q - p);
                                if (!strncmp(p, "https://github.com/lainejones/OpenKick/", 39) &&
                                    !strncasecmp(q - 4, ".zip", 4)) {
                                    memcpy(out_url, p, ulen);
                                    out_url[ulen] = '\0';
                                    free(buf);
                                    fclose(f);
                                    sceIoRemove(tmp_json);
                                    return 1;
                                }
                            }
                            if (q) p = q + 1;
                            else break;
                        }
                    }
                    free(buf);
                }
            }
            fclose(f);
        }
        sceIoRemove(tmp_json);
    }

    if (cancel_flag && *cancel_flag)
        return 0;

    CURL *curl = curl_easy_init();
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, NEXUS_URL_OPENKICK_REL);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "AmigaNexus/1.07 (PSVita)");
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 12L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, dl_discard_cb);
        CURLcode res = curl_easy_perform(curl);
        long http_code = 0;
        const char *eff = NULL;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
        curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &eff);
        if (res == CURLE_OK && http_code >= 200 && http_code < 400 && eff) {
            const char *tag = strstr(eff, "/releases/tag/");
            if (tag) {
                tag += 14;
                char tbuf[64];
                size_t ti = 0;
                while (tag[ti] && tag[ti] != '/' && tag[ti] != '?' && tag[ti] != '#' && ti + 1 < sizeof(tbuf)) {
                    tbuf[ti] = tag[ti];
                    ti++;
                }
                tbuf[ti] = '\0';
                if (tbuf[0]) {
                    const char *ver = (tbuf[0] == 'v' || tbuf[0] == 'V') ? (tbuf + 1) : tbuf;
                    snprintf(out_url, out_sz, "https://github.com/lainejones/OpenKick/releases/download/%s/OpenKick-%s.zip", tbuf, ver);
                    curl_easy_cleanup(curl);
                    return 1;
                }
            }
        }
        curl_easy_cleanup(curl);
    }
    return 0;
}

int nexus_whdload_download_openkick(NexusProgressCb cb, volatile int *cancel_flag, void *user)
{
    nexus_ensure_dirs();
    const char *tmp_zip = NEXUS_WHD_CACHE_DIR "/_openkick.zip";
    const char *tmp_dir = NEXUS_WHD_CACHE_DIR "/_openkick_tmp";
    char url[512];
    resolve_openkick_latest_url(url, sizeof(url), cancel_flag);
    if (!download_url_to_file(url, tmp_zip, nexus_tr(STR_WHD_DOWNLOADING), cb, cancel_flag, user)) {
        if (!strcmp(url, NEXUS_URL_OPENKICK) ||
            !download_url_to_file(NEXUS_URL_OPENKICK, tmp_zip, nexus_tr(STR_WHD_DOWNLOADING), cb, cancel_flag, user))
            return 0;
    }
    if (nexus_whdload_extract_archive(tmp_zip, tmp_dir, cb, cancel_flag, user))
        copy_openkick_files_recursive(tmp_dir, 0);
    sceIoRemove(tmp_zip);
    nexus_scan_kickstarts();
    nexus_whdload_sync_legacy();
    nexus_save_library_cache();
    if (cb)
        cb(nexus_tr(STR_WHD_DONE), 0, 0, 100, user);
    return nexus_whdload_has_openkick();
}

int nexus_whdload_download_sys(NexusProgressCb cb, volatile int *cancel_flag, void *user)
{
    nexus_ensure_dirs();
    write_whdload_base_files();
    const char *tmp_lha = NEXUS_WHD_CACHE_DIR "/_whdload_usr.lha";
    const char *tmp_dir = NEXUS_WHD_CACHE_DIR "/_whdload_tmp";
    if (!download_url_to_file(NEXUS_URL_WHDLOAD, tmp_lha, nexus_tr(STR_WHD_DOWNLOADING), cb, cancel_flag, user))
        return 0;
    whd_install(tmp_lha, NEXUS_ROOT_DIR);
    if (nexus_whdload_extract_archive(tmp_lha, tmp_dir, cb, cancel_flag, user)) {
        find_and_copy_file_recursive(tmp_dir, "WHDLoad", NEXUS_WHD_SYS_DIR "/C/WHDLoad", 0);
        find_and_copy_file_recursive(tmp_dir, "WHDLoad.VFS", NEXUS_WHD_SYS_DIR "/C/WHDLoad.VFS", 0);
        find_and_copy_file_recursive(tmp_dir, "WHDLoadCD32", NEXUS_WHD_SYS_DIR "/C/WHDLoadCD32", 0);
        find_and_copy_file_recursive(tmp_dir, "DIC", NEXUS_WHD_SYS_DIR "/C/DIC", 0);
        find_and_copy_file_recursive(tmp_dir, "RawDIC", NEXUS_WHD_SYS_DIR "/C/RawDIC", 0);
    }
    sceIoRemove(tmp_lha);
    if (cb)
        cb(nexus_tr(STR_WHD_DONE), 0, 0, 100, user);
    return nexus_whdload_has_sys();
}

int nexus_whdload_download_skick(NexusProgressCb cb, volatile int *cancel_flag, void *user)
{
    nexus_ensure_dirs();
    write_whdload_base_files();
    const char *tmp_lha = NEXUS_WHD_CACHE_DIR "/_skick346.lha";
    const char *tmp_dir = NEXUS_WHD_CACHE_DIR "/_skick_tmp";
    if (!download_url_to_file(NEXUS_URL_SKICK, tmp_lha, nexus_tr(STR_WHD_DOWNLOADING), cb, cancel_flag, user))
        return 0;
    whd_install(tmp_lha, NEXUS_ROOT_DIR);
    if (nexus_whdload_extract_archive(tmp_lha, tmp_dir, cb, cancel_flag, user))
        copy_rtb_recursive(tmp_dir, NEXUS_WHD_SYS_DIR "/Devs/Kickstarts", 0);
    sceIoRemove(tmp_lha);
    if (cb)
        cb(nexus_tr(STR_WHD_DONE), 0, 0, 100, user);
    return nexus_whdload_has_skick();
}

int nexus_whdload_download_all(NexusProgressCb cb, volatile int *cancel_flag, void *user)
{
    int ok1 = nexus_whdload_download_sys(cb, cancel_flag, user);
    if (cancel_flag && *cancel_flag)
        return 0;
    int ok2 = nexus_whdload_download_skick(cb, cancel_flag, user);
    return ok1 && ok2;
}

static int find_slave_recursive(const char *root, const char *curr, char *out_dir, size_t out_dir_sz, char *out_slave, size_t out_slave_sz, int depth)
{
    if (depth > 6)
        return 0;
    SceUID dfd = sceIoDopen(curr);
    if (dfd < 0)
        return 0;
    SceIoDirent ent;
    memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] == '.') {
            memset(&ent, 0, sizeof(ent));
            continue;
        }
        char full[NEXUS_MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", curr, ent.d_name);
        if (!SCE_S_ISDIR(ent.d_stat.st_mode)) {
            size_t l = strlen(ent.d_name);
            if (l > 6 && !strcasecmp(ent.d_name + l - 6, ".slave")) {
                snprintf(out_dir, out_dir_sz, "%s", curr);
                snprintf(out_slave, out_slave_sz, "%s", ent.d_name);
                sceIoDclose(dfd);
                return 1;
            }
        }
        memset(&ent, 0, sizeof(ent));
    }
    sceIoDclose(dfd);

    dfd = sceIoDopen(curr);
    if (dfd < 0)
        return 0;
    memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] == '.') {
            memset(&ent, 0, sizeof(ent));
            continue;
        }
        char full[NEXUS_MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", curr, ent.d_name);
        if (SCE_S_ISDIR(ent.d_stat.st_mode)) {
            if (find_slave_recursive(root, full, out_dir, out_dir_sz, out_slave, out_slave_sz, depth + 1)) {
                sceIoDclose(dfd);
                return 1;
            }
        }
        memset(&ent, 0, sizeof(ent));
    }
    sceIoDclose(dfd);
    (void)root;
    return 0;
}

void nexus_whdload_sync_legacy(void)
{
    int have_sys = nexus_whdload_has_sys();
    int have_rtb = nexus_whdload_has_skick();
    int have_vfs = nexus_file_exists(NEXUS_WHD_SYS_DIR "/C/WHDLoad.VFS");
    int have_cd32 = nexus_file_exists(NEXUS_WHD_SYS_DIR "/C/WHDLoadCD32");
    if (!have_sys || !have_rtb || !have_vfs || !have_cd32)
        whd_folders(NEXUS_ROOT_DIR);
    if (!have_sys || !have_rtb || !have_vfs) {
        const char *alt_dirs[] = {
            "ux0:data/amiganexus/whdload_sys",
            "ux0:data/uae4arm/whdload-system",
            "ux0:data/uae4all/whdload",
            "ux0:data/uae4all/whdload_base",
            "ux0:data/uae4arm/whdload",
            "ux0:data/uae4arm/whdload_base",
            NULL
        };
        for (int a = 0; alt_dirs[a]; a++) {
            if (!nexus_whdload_has_sys())
                find_and_copy_file_recursive(alt_dirs[a], "WHDLoad", NEXUS_WHD_SYS_DIR "/C/WHDLoad", 0);
            if (!nexus_file_exists(NEXUS_WHD_SYS_DIR "/C/WHDLoad.VFS"))
                find_and_copy_file_recursive(alt_dirs[a], "WHDLoad.VFS", NEXUS_WHD_SYS_DIR "/C/WHDLoad.VFS", 0);
            if (!nexus_file_exists(NEXUS_WHD_SYS_DIR "/C/WHDLoadCD32"))
                find_and_copy_file_recursive(alt_dirs[a], "WHDLoadCD32", NEXUS_WHD_SYS_DIR "/C/WHDLoadCD32", 0);
            if (!nexus_whdload_has_skick())
                copy_rtb_recursive(alt_dirs[a], NEXUS_WHD_SYS_DIR "/Devs/Kickstarts", 0);
        }
    }
    struct KickMap {
        int kind;
        const char *dest_name;
    };
    const KickMap maps[] = {
        { NEXUS_KICK_A500_12, "kick33180.A500" },
        { NEXUS_KICK_A500_13, "kick34005.A500" },
        { NEXUS_KICK_A600_205, "kick40063.A600" },
        { NEXUS_KICK_A1200_31, "kick40068.A1200" },
        { NEXUS_KICK_A4000_31, "kick40068.A4000" },
        { NEXUS_KICK_CD32, "kick40060.CD32" }
    };
    int any_kick_missing = 0;
    for (int i = 0; i < 6; i++) {
        char dst[NEXUS_MAX_PATH];
        snprintf(dst, sizeof(dst), "%s/Devs/Kickstarts/%s", NEXUS_WHD_SYS_DIR, maps[i].dest_name);
        if (!nexus_file_exists(dst)) {
            any_kick_missing = 1;
            break;
        }
    }
    if (!any_kick_missing)
        return;
    if (g_nexus_kick_count == 0 && !nexus_load_library_cache())
        nexus_scan_kickstarts();
    for (int i = 0; i < 6; i++) {
        char dst[NEXUS_MAX_PATH];
        snprintf(dst, sizeof(dst), "%s/Devs/Kickstarts/%s", NEXUS_WHD_SYS_DIR, maps[i].dest_name);
        if (nexus_file_exists(dst))
            continue;
        for (int k = 0; k < g_nexus_kick_count; k++) {
            if (g_nexus_kicks[k].kind == maps[i].kind) {
                copy_file_simple(g_nexus_kicks[k].path, dst);
                break;
            }
        }
    }
}

int nexus_whdload_prepare_game(NexusLaunchContext *ctx, NexusProgressCb cb, volatile int *cancel_flag, void *user)
{
    if (!ctx)
        return 0;
    int fast_ready = whd_installed(NEXUS_ROOT_DIR) && nexus_whdload_has_skick();
    int have_main_kicks = nexus_file_exists(NEXUS_WHD_SYS_DIR "/Devs/Kickstarts/kick34005.A500") ||
                          nexus_file_exists(NEXUS_WHD_SYS_DIR "/Devs/Kickstarts/kick40068.A1200");
    if (!fast_ready || !have_main_kicks) {
        nexus_ensure_dirs();
        nexus_whdload_sync_legacy();
    }
    if (!whd_installed(NEXUS_ROOT_DIR))
        return 0;

    std::string launch_file = ctx->game.primary_path;
    if (!ctx->game.is_archive_whd && !nexus_file_exists(ctx->game.primary_path) && nexus_dir_exists(ctx->game.primary_path)) {
        char slave_dir[NEXUS_MAX_PATH] = {0};
        char slave_name[128] = {0};
        if (!find_slave_recursive(ctx->game.primary_path, ctx->game.primary_path, slave_dir, sizeof(slave_dir), slave_name, sizeof(slave_name), 0))
            return 0;
        launch_file = std::string(slave_dir) + "/" + slave_name;
    }

    snprintf(ctx->whd_game_dir, sizeof(ctx->whd_game_dir), "%s", launch_file.c_str());

    std::vector<std::string> roms;
    if (!nexus_file_exists(NEXUS_WHD_SYS_DIR "/Devs/Kickstarts/kick34005.A500") &&
        !nexus_file_exists(NEXUS_WHD_SYS_DIR "/Devs/Kickstarts/kick40068.A1200")) {
        if (g_nexus_kick_count == 0 && !nexus_load_library_cache())
            nexus_scan_kickstarts();
        for (int i = 0; i < g_nexus_kick_count; i++)
            roms.push_back(g_nexus_kicks[i].path);
    }

    std::string err = whd_prepare(launch_file, false, NEXUS_ROOT_DIR, NEXUS_KICK_DIR, roms);
    if (!err.empty()) {
        printf("whd_prepare error: %s\n", err.c_str());
        return 0;
    }

    if (cb)
        cb(nexus_tr(STR_LAUNCHING), 0, 0, 90, user);
    return 1;
}

static void url_encode_name(const char *src, char *out, size_t out_sz)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t j = 0;
    for (size_t i = 0; src && src[i] && j + 4 < out_sz; i++) {
        unsigned char c = (unsigned char)src[i];
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '(' || c == ')') {
            out[j++] = (char)c;
        } else if (c == '&' || c == '*' || c == '/' || c == ':' || c == '?' || c == '<' || c == '>' || c == '|') {
            out[j++] = '_';
        } else {
            out[j++] = '%';
            out[j++] = hex[(c >> 4) & 0xF];
            out[j++] = hex[c & 0xF];
        }
    }
    out[j] = '\0';
}

int nexus_cover_download(NexusGameEntry *g, char *out_msg, size_t out_msg_sz)
{
    if (!g)
        return 0;
    nexus_ensure_dirs();
    char clean[128];
    snprintf(clean, sizeof(clean), "%s", g->title);
    char *par = strchr(clean, '(');
    if (par && par > clean) {
        *par = '\0';
        size_t l = strlen(clean);
        while (l > 0 && clean[l - 1] == ' ')
            clean[--l] = '\0';
    }
    char enc[256];
    url_encode_name(clean, enc, sizeof(enc));

    char dest[NEXUS_MAX_PATH];
    snprintf(dest, sizeof(dest), "%s/%s.png", NEXUS_COVERS_DIR, g->clean_key);

    char url[512];
    snprintf(url, sizeof(url), "%s/Named_Boxarts/%s.png", NEXUS_THUMB_BASE, enc);
    if (download_url_to_file(url, dest, "Cover", NULL, NULL, NULL)) {
        snprintf(g->cover_path, sizeof(g->cover_path), "%s", dest);
        g->cover_checked = 1;
        if (out_msg)
            snprintf(out_msg, out_msg_sz, "%s", nexus_tr(STR_COVER_OK));
        return 1;
    }

    snprintf(url, sizeof(url), "%s/Named_Snaps/%s.png", NEXUS_THUMB_BASE, enc);
    if (download_url_to_file(url, dest, "Cover", NULL, NULL, NULL)) {
        snprintf(g->cover_path, sizeof(g->cover_path), "%s", dest);
        g->cover_checked = 1;
        if (out_msg)
            snprintf(out_msg, out_msg_sz, "%s", nexus_tr(STR_COVER_OK));
        return 1;
    }

    if (out_msg)
        snprintf(out_msg, out_msg_sz, "%s", nexus_tr(STR_COVER_FAIL));
    return 0;
}

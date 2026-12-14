#ifdef __SWITCH__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "sysconfig.h"
#include "sysdeps.h"
#include "config.h"
#include "options.h"
#include "uae.h"
#include "sound.h"
#include "disk.h"
#include "memory-uae.h"
#include "custom.h"
#include "xwin.h"
#include "drawing.h"
#include "menu.h"
#include "menu_config.h"
#include "savestate.h"
#include "gui.h"
#include "cfgfile.h"
#include "cdrom.h"
#include "libchdr/chd.h"
#include "libchdr/cdrom.h"
#include "hdf_manager.h"
#include "midi_synth.h"
#include "autoconf.h"

#include <SDL_image.h>


#include "uae_gui_switch.h"
#include "whdload_manager_switch.h"
#include "m3u_manager.h"
#include "sdl2_to_sdl1.h"
#include "cover_manager_switch.h"
#include "game_metadata_switch.h"

static bool s_ftp_modal_active = false;
static int s_ftp_modal_frames = 0;

const char *switch_shader_label(int s) {
    switch (s) {
        case 0: return "None";
        case 1: return "Sharp Bilinear";
        case 2: return "Bilinear";
        case 3: return "Point (Nearest)";
        case 4: return "CRT-Lottes";
        case 5: return "CRT-Easymode";
        case 6: return "Scanlines (50%)";
        case 7: return "Scale2x";
        case 8: return "Pixel-Perfect Integer";
        case 9: return "Classic CRT";
        default: return "None";
    }
}
int switch_shader_cycle(int s, int dir) {
    int res = s + dir;
    if (res < 0) res = 9;
    if (res > 9) res = 0;
    return res;
}
#include <sys/socket.h>
#include <sys/select.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <pthread.h>

static char s_switch_ftp_ip[64] = "127.0.0.1";
static int s_switch_ftp_port = 5000;
static volatile int s_switch_ftp_running = 0;

void switch_library_mark_dirty(void);
static void switch_unmount_cd32(void);
static void switch_reset_media_state(void);
static int s_switch_server_fd = -1;
static pthread_t s_switch_ftp_thread;

#define MAX_FTP_CLIENTS 8
static int s_switch_client_fds[MAX_FTP_CLIENTS] = { -1, -1, -1, -1, -1, -1, -1, -1 };
static pthread_mutex_t s_switch_clients_mutex = PTHREAD_MUTEX_INITIALIZER;

static void switch_ftp_register_client(int fd) {
    pthread_mutex_lock(&s_switch_clients_mutex);
    for (int i = 0; i < MAX_FTP_CLIENTS; i++) {
        if (s_switch_client_fds[i] < 0) {
            s_switch_client_fds[i] = fd;
            break;
        }
    }
    pthread_mutex_unlock(&s_switch_clients_mutex);
}

static void switch_ftp_unregister_client(int fd) {
    pthread_mutex_lock(&s_switch_clients_mutex);
    for (int i = 0; i < MAX_FTP_CLIENTS; i++) {
        if (s_switch_client_fds[i] == fd) {
            s_switch_client_fds[i] = -1;
            break;
        }
    }
    pthread_mutex_unlock(&s_switch_clients_mutex);
}

static int switch_ftp_get_client_count(void) {
    int count = 0;
    pthread_mutex_lock(&s_switch_clients_mutex);
    for (int i = 0; i < MAX_FTP_CLIENTS; i++) {
        if (s_switch_client_fds[i] >= 0) count++;
    }
    pthread_mutex_unlock(&s_switch_clients_mutex);
    return count;
}

static void switch_ftp_refresh_ip(void) {
    Result rc = nifmInitialize(NifmServiceType_User);
    if (R_SUCCEEDED(rc)) {
        u32 ip_val = 0;
        if (R_SUCCEEDED(nifmGetCurrentIpAddress(&ip_val)) && ip_val != 0) {
            struct in_addr in;
            in.s_addr = ip_val;
            char *ip_str = inet_ntoa(in);
            if (ip_str && strcmp(ip_str, "0.0.0.0") != 0 && strcmp(ip_str, "127.0.0.1") != 0) {
                snprintf(s_switch_ftp_ip, sizeof(s_switch_ftp_ip), "%s", ip_str);
            }
        }
        nifmExit();
    }
}

static void ftp_normalize_virtual_path(const char *v_cwd, const char *arg, char *out, size_t out_sz) {
    char combined[768];
    char normalized[768] = "/";
    const char *p;

    if (!arg || arg[0] == '\0') {
        snprintf(combined, sizeof(combined), "%s", v_cwd ? v_cwd : "/");
    } else if (arg[0] == '/') {
        snprintf(combined, sizeof(combined), "%s", arg);
    } else if (v_cwd && strcmp(v_cwd, "/") != 0) {
        snprintf(combined, sizeof(combined), "%s/%s", v_cwd, arg);
    } else {
        snprintf(combined, sizeof(combined), "/%s", arg);
    }

    p = combined;
    while (*p) {
        const char *segment;
        size_t segment_len;
        char *last_slash;
        size_t used;

        while (*p == '/') p++;
        if (*p == '\0') break;
        segment = p;
        while (*p && *p != '/') p++;
        segment_len = (size_t)(p - segment);

        if (segment_len == 1 && segment[0] == '.') continue;
        if (segment_len == 2 && segment[0] == '.' && segment[1] == '.') {
            last_slash = strrchr(normalized + 1, '/');
            if (last_slash)
                *last_slash = '\0';
            else
                normalized[1] = '\0';
            continue;
        }

        used = strlen(normalized);
        if (used > 1) {
            if (used + 1 + segment_len >= sizeof(normalized)) break;
            normalized[used++] = '/';
        } else {
            if (used + segment_len >= sizeof(normalized)) break;
        }
        memcpy(normalized + used, segment, segment_len);
        normalized[used + segment_len] = '\0';
    }

    snprintf(out, out_sz, "%s", normalized);
}

static void ftp_resolve_path(const char *v_cwd, const char *arg, char *out_fs, size_t out_sz) {
    char virtual_path[768];
    ftp_normalize_virtual_path(v_cwd, arg, virtual_path, sizeof(virtual_path));
    if (strcmp(virtual_path, "/sdmc") == 0 || strcmp(virtual_path, "/sdmc/") == 0) {
        snprintf(out_fs, out_sz, "sdmc:/");
    } else if (strncmp(virtual_path, "/sdmc/", 6) == 0) {
        snprintf(out_fs, out_sz, "sdmc:/%s", virtual_path + 6);
    } else if (strcmp(virtual_path, "/") == 0) {
        snprintf(out_fs, out_sz, "./");
    } else {
        snprintf(out_fs, out_sz, ".%s", virtual_path);
    }
}

static void ftp_ensure_dir(const char *path) {
    char buffer[512];
    strncpy(buffer, path, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';
    for (char *p = buffer; *p; p++) {
        if (*p == '\\') *p = '/';
    }
    char *start = buffer;
    if (strncmp(buffer, "sdmc:/", 6) == 0) {
        start = buffer + 6;
    } else if (strncmp(buffer, "./", 2) == 0) {
        start = buffer + 2;
    }
    for (char *p = start; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(buffer, 0777);
            *p = '/';
        }
    }
    mkdir(buffer, 0777);
}

static int ftp_accept_data(int *pasv_fd_ptr) {
    if (!pasv_fd_ptr || *pasv_fd_ptr < 0) return -1;
    struct sockaddr_in d_addr;
    socklen_t d_len = sizeof(d_addr);
    struct timeval tv;
    tv.tv_sec = 15;
    tv.tv_usec = 0;
    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(*pasv_fd_ptr, &rfds);
    int s = select(*pasv_fd_ptr + 1, &rfds, NULL, NULL, &tv);
    if (s <= 0) {
        close(*pasv_fd_ptr);
        *pasv_fd_ptr = -1;
        return -1;
    }
    int data_client = accept(*pasv_fd_ptr, (struct sockaddr*)&d_addr, &d_len);
    close(*pasv_fd_ptr);
    *pasv_fd_ptr = -1;
    if (data_client >= 0) {
        struct timeval dtv;
        dtv.tv_sec = 15;
        dtv.tv_usec = 0;
        setsockopt(data_client, SOL_SOCKET, SO_RCVTIMEO, &dtv, sizeof(dtv));
        setsockopt(data_client, SOL_SOCKET, SO_SNDTIMEO, &dtv, sizeof(dtv));
    }
    return data_client;
}

struct FtpClientContext {
    int client_fd;
};

static void* switch_ftp_client_session(void *arg) {
    FtpClientContext *ctx = (FtpClientContext*)arg;
    int client_fd = ctx->client_fd;
    free(ctx);
    switch_ftp_register_client(client_fd);

    struct sockaddr_in client_loc;
    socklen_t loc_len = sizeof(client_loc);
    if (getsockname(client_fd, (struct sockaddr*)&client_loc, &loc_len) == 0 && client_loc.sin_addr.s_addr != 0) {
        if (client_loc.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) {
            char *conn_ip = inet_ntoa(client_loc.sin_addr);
            if (conn_ip && strcmp(conn_ip, "0.0.0.0") != 0 && strcmp(conn_ip, "127.0.0.1") != 0) {
                snprintf(s_switch_ftp_ip, sizeof(s_switch_ftp_ip), "%s", conn_ip);
            }
        }
    }

    struct timeval ctv;
    ctv.tv_sec = 60;
    ctv.tv_usec = 0;
    setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &ctv, sizeof(ctv));

    const char *welcome = "220 AmigaNexus Switch FTP Server Ready\r\n";
    send(client_fd, welcome, strlen(welcome), 0);

    char buf[1024];
    char pending[4096];
    size_t pending_len = 0;
    int pasv_fd = -1;
    char v_cwd[512] = "/";
    char rnfr_path[768] = "";
    off_t rest_offset = 0;

    while (s_switch_ftp_running) {
        size_t line_len = 0;
        bool have_line = false;
        bool disconnected = false;

        while (!have_line) {
            char *newline = (char*)memchr(pending, '\n', pending_len);
            if (newline) {
                line_len = (size_t)(newline - pending) + 1;
                have_line = true;
                break;
            }
            if (pending_len >= sizeof(pending) - 1) {
                const char *err = "500 Command line too long.\r\n";
                send(client_fd, err, strlen(err), 0);
                pending_len = 0;
                continue;
            }
            int len = recv(client_fd, pending + pending_len, sizeof(pending) - pending_len - 1, 0);
            if (len == 0) {
                disconnected = true;
                break;
            }
            if (len < 0) {
                if (s_switch_ftp_running && (errno == EAGAIN || errno == EWOULDBLOCK || errno == ETIMEDOUT)) {
                    continue;
                }
                pending_len = 0;
                disconnected = true;
                break;
            }
            pending_len += (size_t)len;
            pending[pending_len] = '\0';
        }
        if (!have_line) {
            if (!s_switch_ftp_running || disconnected) break;
            continue;
        }
        if (line_len >= sizeof(buf)) {
            const char *err = "500 Command line too long.\r\n";
            send(client_fd, err, strlen(err), 0);
        } else {
            memcpy(buf, pending, line_len);
            buf[line_len] = '\0';
        }
        memmove(pending, pending + line_len, pending_len - line_len);
        pending_len -= line_len;
        if (line_len >= sizeof(buf)) continue;

        char *p = buf;
        while (*p == ' ' || *p == '\t') p++;
        char *cmd = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
        if (*p) {
            *p++ = '\0';
            while (*p == ' ' || *p == '\t') p++;
        }
        char *arg_val = p;
        char *end = arg_val + strlen(arg_val);
        while (end > arg_val && (*(end-1) == '\r' || *(end-1) == '\n' || *(end-1) == ' ')) {
            *(--end) = '\0';
        }
        if (arg_val[0] == '\0') arg_val = NULL;
        if (arg_val && arg_val[0] == '"') {
            arg_val++;
            char *q = strrchr(arg_val, '"');
            if (q) *q = '\0';
        }
        if (arg_val && arg_val[0] == '\0') arg_val = NULL;
        if (cmd[0] == '\0') continue;

        if (strcasecmp(cmd, "USER") == 0 || strcasecmp(cmd, "PASS") == 0) {
            const char *res = "230 User logged in.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "SYST") == 0) {
            const char *res = "215 UNIX Type: L8\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "FEAT") == 0) {
            const char *res = "211-Features:\r\n PASV\r\n EPSV\r\n UTF8\r\n SIZE\r\n MDTM\r\n MLST type*;size*;modify*;\r\n REST STREAM\r\n211 End\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "OPTS") == 0) {
            const char *res = "200 OPTS command successful.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "NOOP") == 0) {
            const char *res = "200 OK.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "PWD") == 0 || strcasecmp(cmd, "XPWD") == 0) {
            char res[256];
            snprintf(res, sizeof(res), "257 \"%s\" is current directory\r\n", v_cwd);
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "TYPE") == 0) {
            const char *res = "200 Type set to I.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "MODE") == 0) {
            const char *res = "200 Mode set to S.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "STRU") == 0) {
            const char *res = "200 Structure set to F.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "ABOR") == 0) {
            const char *res = "226 ABOR command successful.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "ALLO") == 0) {
            const char *res = "200 OK.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "STAT") == 0) {
            const char *res = "211 AmigaNexus Switch FTP Server status OK.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "SITE") == 0) {
            const char *res = "200 Command OK.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "REST") == 0) {
            if (arg_val) {
                rest_offset = (off_t)strtoll(arg_val, NULL, 10);
                if (rest_offset < 0) rest_offset = 0;
            } else {
                rest_offset = 0;
            }
            char res[128];
            snprintf(res, sizeof(res), "350 Restart position accepted (%lld).\r\n", (long long)rest_offset);
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "PASV") == 0) {
            if (pasv_fd >= 0) close(pasv_fd);
            pasv_fd = socket(AF_INET, SOCK_STREAM, 0);
            int opt = 1;
            setsockopt(pasv_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
            struct sockaddr_in p_addr;
            memset(&p_addr, 0, sizeof(p_addr));
            p_addr.sin_family = AF_INET;
            p_addr.sin_addr.s_addr = INADDR_ANY;
            p_addr.sin_port = 0;
            bind(pasv_fd, (struct sockaddr*)&p_addr, sizeof(p_addr));
            listen(pasv_fd, 1);

            socklen_t addr_len = sizeof(p_addr);
            getsockname(pasv_fd, (struct sockaddr*)&p_addr, &addr_len);
            int assigned_port = ntohs(p_addr.sin_port);

            unsigned int ip1 = 127, ip2 = 0, ip3 = 0, ip4 = 1;
            struct sockaddr_in cl_loc;
            socklen_t cl_len = sizeof(cl_loc);
            if (getsockname(client_fd, (struct sockaddr*)&cl_loc, &cl_len) == 0 && cl_loc.sin_addr.s_addr != 0) {
                unsigned char *ip_bytes = (unsigned char*)&cl_loc.sin_addr.s_addr;
                ip1 = ip_bytes[0];
                ip2 = ip_bytes[1];
                ip3 = ip_bytes[2];
                ip4 = ip_bytes[3];
            } else {
                sscanf(s_switch_ftp_ip, "%u.%u.%u.%u", &ip1, &ip2, &ip3, &ip4);
            }
            char pasv_res[128];
            snprintf(pasv_res, sizeof(pasv_res), "227 Entering Passive Mode (%u,%u,%u,%u,%d,%d)\r\n",
                     ip1, ip2, ip3, ip4, assigned_port >> 8, assigned_port & 0xFF);
            send(client_fd, pasv_res, strlen(pasv_res), 0);
        } else if (strcasecmp(cmd, "EPSV") == 0) {
            if (pasv_fd >= 0) close(pasv_fd);
            pasv_fd = socket(AF_INET, SOCK_STREAM, 0);
            int opt = 1;
            setsockopt(pasv_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
            struct sockaddr_in p_addr;
            memset(&p_addr, 0, sizeof(p_addr));
            p_addr.sin_family = AF_INET;
            p_addr.sin_addr.s_addr = INADDR_ANY;
            p_addr.sin_port = 0;
            bind(pasv_fd, (struct sockaddr*)&p_addr, sizeof(p_addr));
            listen(pasv_fd, 1);

            socklen_t addr_len = sizeof(p_addr);
            getsockname(pasv_fd, (struct sockaddr*)&p_addr, &addr_len);
            int assigned_port = ntohs(p_addr.sin_port);

            char epsv_res[128];
            snprintf(epsv_res, sizeof(epsv_res), "229 Entering Extended Passive Mode (|||%d|)\r\n", assigned_port);
            send(client_fd, epsv_res, strlen(epsv_res), 0);
        } else if (strcasecmp(cmd, "LIST") == 0) {
            const char *res = "150 Opening data connection for directory list.\r\n";
            send(client_fd, res, strlen(res), 0);

            int data_client = ftp_accept_data(&pasv_fd);
            if (data_client >= 0) {
                char virt_check[512];
                const char *target = (arg_val && arg_val[0] != '-') ? arg_val : "";
                ftp_normalize_virtual_path(v_cwd, target, virt_check, sizeof(virt_check));
                char fs_path[768];
                ftp_resolve_path(v_cwd, target, fs_path, sizeof(fs_path));
                DIR *d = opendir(fs_path);
                if (!d) {
                    char with_slash[780];
                    snprintf(with_slash, sizeof(with_slash), "%s/", fs_path);
                    d = opendir(with_slash);
                }
                if (strcmp(virt_check, "/") == 0) {
                    const char *sdmc_line = "drwxr-xr-x 1 root root 0 Jan 01 2026 sdmc\r\n";
                    send(data_client, sdmc_line, strlen(sdmc_line), 0);
                }
                if (d) {
                    static const char *k_ftp_months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
                    struct dirent *de;
                    size_t plen = strlen(fs_path);
                    bool has_slash = (plen > 0 && fs_path[plen - 1] == '/');
                    while ((de = readdir(d)) != NULL) {
                        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
                        if (strcmp(virt_check, "/") == 0 && strcmp(de->d_name, "sdmc") == 0) continue;
                        char lbuf[512];
                        char fullp[768];
                        if (has_slash)
                            snprintf(fullp, sizeof(fullp), "%s%s", fs_path, de->d_name);
                        else
                            snprintf(fullp, sizeof(fullp), "%s/%s", fs_path, de->d_name);
                        struct stat st;
                        memset(&st, 0, sizeof(st));
                        stat(fullp, &st);
                        bool is_d = S_ISDIR(st.st_mode);
                        struct tm *gm = gmtime(&st.st_mtime);
                        int mon = gm ? gm->tm_mon : 0;
                        int mday = gm ? gm->tm_mday : 1;
                        int year = gm ? gm->tm_year + 1900 : 2026;
                        if (mon < 0 || mon > 11) mon = 0;
                        snprintf(lbuf, sizeof(lbuf), "%crwxr-xr-x 1 root root %llu %s %02d %04d %s\r\n",
                                 is_d ? 'd' : '-', (unsigned long long)st.st_size, k_ftp_months[mon], mday, year, de->d_name);
                        send(data_client, lbuf, strlen(lbuf), 0);
                    }
                    closedir(d);
                }
                close(data_client);
                const char *done = "226 Directory send OK.\r\n";
                send(client_fd, done, strlen(done), 0);
            } else {
                const char *err = "425 Can't open data connection.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "NLST") == 0) {
            const char *res = "150 Opening data connection for file list.\r\n";
            send(client_fd, res, strlen(res), 0);

            int data_client = ftp_accept_data(&pasv_fd);
            if (data_client >= 0) {
                char virt_check[512];
                const char *target = (arg_val && arg_val[0] != '-') ? arg_val : "";
                ftp_normalize_virtual_path(v_cwd, target, virt_check, sizeof(virt_check));
                char fs_path[768];
                ftp_resolve_path(v_cwd, target, fs_path, sizeof(fs_path));
                DIR *d = opendir(fs_path);
                if (!d) {
                    char with_slash[780];
                    snprintf(with_slash, sizeof(with_slash), "%s/", fs_path);
                    d = opendir(with_slash);
                }
                if (strcmp(virt_check, "/") == 0) {
                    const char *sdmc_line = "sdmc\r\n";
                    send(data_client, sdmc_line, strlen(sdmc_line), 0);
                }
                if (d) {
                    struct dirent *de;
                    while ((de = readdir(d)) != NULL) {
                        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
                        if (strcmp(virt_check, "/") == 0 && strcmp(de->d_name, "sdmc") == 0) continue;
                        char lbuf[512];
                        snprintf(lbuf, sizeof(lbuf), "%s\r\n", de->d_name);
                        send(data_client, lbuf, strlen(lbuf), 0);
                    }
                    closedir(d);
                }
                close(data_client);
                const char *done = "226 Transfer complete.\r\n";
                send(client_fd, done, strlen(done), 0);
            } else {
                const char *err = "425 Can't open data connection.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "MLSD") == 0) {
            const char *res = "150 Opening BINARY mode data connection for MLSD.\r\n";
            send(client_fd, res, strlen(res), 0);

            int data_client = ftp_accept_data(&pasv_fd);
            if (data_client >= 0) {
                char virt_check[512];
                const char *target = (arg_val && arg_val[0] != '-') ? arg_val : "";
                ftp_normalize_virtual_path(v_cwd, target, virt_check, sizeof(virt_check));
                char fs_path[768];
                ftp_resolve_path(v_cwd, target, fs_path, sizeof(fs_path));
                DIR *d = opendir(fs_path);
                if (!d) {
                    char with_slash[780];
                    snprintf(with_slash, sizeof(with_slash), "%s/", fs_path);
                    d = opendir(with_slash);
                }
                if (strcmp(virt_check, "/") == 0) {
                    const char *sdmc_line = "type=dir;modify=20260101000000; sdmc\r\n";
                    send(data_client, sdmc_line, strlen(sdmc_line), 0);
                }
                if (d) {
                    struct dirent *de;
                    size_t plen = strlen(fs_path);
                    bool has_slash = (plen > 0 && fs_path[plen - 1] == '/');
                    while ((de = readdir(d)) != NULL) {
                        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
                        if (strcmp(virt_check, "/") == 0 && strcmp(de->d_name, "sdmc") == 0) continue;
                        char lbuf[512];
                        char fullp[768];
                        if (has_slash)
                            snprintf(fullp, sizeof(fullp), "%s%s", fs_path, de->d_name);
                        else
                            snprintf(fullp, sizeof(fullp), "%s/%s", fs_path, de->d_name);
                        struct stat st;
                        memset(&st, 0, sizeof(st));
                        stat(fullp, &st);
                        bool is_d = S_ISDIR(st.st_mode);
                        struct tm *gm = gmtime(&st.st_mtime);
                        char time_str[32];
                        if (gm) {
                            snprintf(time_str, sizeof(time_str), "%04d%02d%02d%02d%02d%02d",
                                     gm->tm_year + 1900, gm->tm_mon + 1, gm->tm_mday,
                                     gm->tm_hour, gm->tm_min, gm->tm_sec);
                        } else {
                            snprintf(time_str, sizeof(time_str), "20260101000000");
                        }
                        if (is_d) {
                            snprintf(lbuf, sizeof(lbuf), "type=dir;modify=%s; %s\r\n", time_str, de->d_name);
                        } else {
                            snprintf(lbuf, sizeof(lbuf), "type=file;size=%llu;modify=%s; %s\r\n",
                                     (unsigned long long)st.st_size, time_str, de->d_name);
                        }
                        send(data_client, lbuf, strlen(lbuf), 0);
                    }
                    closedir(d);
                }
                close(data_client);
                const char *done = "226 MLSD complete.\r\n";
                send(client_fd, done, strlen(done), 0);
            } else {
                const char *err = "425 Can't open data connection.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "MLST") == 0) {
            char virt_path[768];
            ftp_normalize_virtual_path(v_cwd, arg_val, virt_path, sizeof(virt_path));
            char fs_path[768];
            ftp_resolve_path(v_cwd, arg_val, fs_path, sizeof(fs_path));
            struct stat st;
            memset(&st, 0, sizeof(st));
            bool ok = false;
            bool is_d = false;
            if (strcmp(virt_path, "/") == 0 || strcmp(virt_path, "/sdmc") == 0) {
                ok = true;
                is_d = true;
            } else if (stat(fs_path, &st) == 0) {
                ok = true;
                is_d = S_ISDIR(st.st_mode);
            }
            if (!ok) {
                const char *err = "550 File or directory not found.\r\n";
                send(client_fd, err, strlen(err), 0);
            } else {
                struct tm *gm = gmtime(&st.st_mtime);
                char time_str[32];
                if (gm) {
                    snprintf(time_str, sizeof(time_str), "%04d%02d%02d%02d%02d%02d",
                             gm->tm_year + 1900, gm->tm_mon + 1, gm->tm_mday,
                             gm->tm_hour, gm->tm_min, gm->tm_sec);
                } else {
                    snprintf(time_str, sizeof(time_str), "20260101000000");
                }
                char res[1024];
                if (is_d) {
                    snprintf(res, sizeof(res), "250-Listing %s\r\n type=dir;modify=%s; %s\r\n250 End\r\n",
                             virt_path, time_str, virt_path);
                } else {
                    snprintf(res, sizeof(res), "250-Listing %s\r\n type=file;size=%llu;modify=%s; %s\r\n250 End\r\n",
                             virt_path, (unsigned long long)st.st_size, time_str, virt_path);
                }
                send(client_fd, res, strlen(res), 0);
            }
        } else if (strcasecmp(cmd, "CWD") == 0 || strcasecmp(cmd, "XCWD") == 0) {
            char new_cwd[512];
            ftp_normalize_virtual_path(v_cwd, arg_val, new_cwd, sizeof(new_cwd));

            if (strcmp(new_cwd, "/") == 0 || strcmp(new_cwd, "/sdmc") == 0) {
                strncpy(v_cwd, new_cwd, sizeof(v_cwd) - 1);
                v_cwd[sizeof(v_cwd) - 1] = '\0';
                const char *res = "250 Directory successfully changed.\r\n";
                send(client_fd, res, strlen(res), 0);
            } else {
                char fs_path[768];
                ftp_resolve_path(new_cwd, "", fs_path, sizeof(fs_path));
                DIR *test_d = opendir(fs_path);
                if (!test_d) {
                    char with_slash[780];
                    snprintf(with_slash, sizeof(with_slash), "%s/", fs_path);
                    test_d = opendir(with_slash);
                }
                struct stat st;
                if (test_d || (stat(fs_path, &st) == 0 && S_ISDIR(st.st_mode))) {
                    if (test_d) closedir(test_d);
                    strncpy(v_cwd, new_cwd, sizeof(v_cwd) - 1);
                    v_cwd[sizeof(v_cwd) - 1] = '\0';
                    const char *res = "250 Directory successfully changed.\r\n";
                    send(client_fd, res, strlen(res), 0);
                } else {
                    const char *err = "550 Directory not found.\r\n";
                    send(client_fd, err, strlen(err), 0);
                }
            }
        } else if (strcasecmp(cmd, "CDUP") == 0 || strcasecmp(cmd, "XCUP") == 0) {
            ftp_normalize_virtual_path(v_cwd, "..", v_cwd, sizeof(v_cwd));
            const char *res = "200 Directory changed to parent.\r\n";
            send(client_fd, res, strlen(res), 0);
        } else if (strcasecmp(cmd, "MDTM") == 0) {
            char fullp[768];
            ftp_resolve_path(v_cwd, arg_val, fullp, sizeof(fullp));
            struct stat st;
            if (stat(fullp, &st) == 0) {
                struct tm *gm = gmtime(&st.st_mtime);
                char res[128];
                if (gm) {
                    snprintf(res, sizeof(res), "213 %04d%02d%02d%02d%02d%02d\r\n",
                             gm->tm_year + 1900, gm->tm_mon + 1, gm->tm_mday, gm->tm_hour, gm->tm_min, gm->tm_sec);
                } else {
                    snprintf(res, sizeof(res), "213 20260101000000\r\n");
                }
                send(client_fd, res, strlen(res), 0);
            } else {
                const char *err = "550 File not found.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "RETR") == 0) {
            char fullp[768];
            ftp_resolve_path(v_cwd, arg_val, fullp, sizeof(fullp));
            FILE *f = fopen(fullp, "rb");
            if (f) {
                if (rest_offset > 0) {
                    fseek(f, (long)rest_offset, SEEK_SET);
                    rest_offset = 0;
                }
                const char *res = "150 Opening BINARY mode data connection.\r\n";
                send(client_fd, res, strlen(res), 0);
                int data_client = ftp_accept_data(&pasv_fd);
                if (data_client >= 0) {
                    char *file_buf = (char*)malloc(64 * 1024);
                    if (file_buf) {
                        size_t rb;
                        while (s_switch_ftp_running && (rb = fread(file_buf, 1, 64 * 1024, f)) > 0) {
                            send(data_client, file_buf, rb, 0);
                        }
                        free(file_buf);
                    }
                    close(data_client);
                    const char *done = "226 Transfer complete.\r\n";
                    send(client_fd, done, strlen(done), 0);
                } else {
                    const char *err = "425 Can't open data connection.\r\n";
                    send(client_fd, err, strlen(err), 0);
                }
                fclose(f);
            } else {
                rest_offset = 0;
                const char *err = "550 File not found.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "STOR") == 0) {
            char fullp[768];
            ftp_resolve_path(v_cwd, arg_val, fullp, sizeof(fullp));
            char *sep = strrchr(fullp, '/');
            if (sep) {
                *sep = '\0';
                ftp_ensure_dir(fullp);
                *sep = '/';
            }
            FILE *f = NULL;
            if (rest_offset > 0) {
                f = fopen(fullp, "r+b");
                if (f) {
                    fseek(f, (long)rest_offset, SEEK_SET);
                }
            }
            if (!f) {
                f = fopen(fullp, "wb");
            }
            rest_offset = 0;
            if (!f) {
                remove(fullp);
                f = fopen(fullp, "wb");
            }
            if (!f) {
                write_log("[SWITCH] FTP: STOR '%s' -> fopen('%s') failed: errno=%d (%s)\n",
                          arg_val ? arg_val : "", fullp, errno, strerror(errno));
            }
            if (f) {
                const char *res = "150 Ok to send data.\r\n";
                send(client_fd, res, strlen(res), 0);
                int data_client = ftp_accept_data(&pasv_fd);
                if (data_client >= 0) {
                    char *file_buf = (char*)malloc(64 * 1024);
                    if (file_buf) {
                        int rb;
                        while (s_switch_ftp_running && (rb = recv(data_client, file_buf, 64 * 1024, 0)) > 0) {
                            fwrite(file_buf, 1, rb, f);
                        }
                        free(file_buf);
                    }
                    close(data_client);
                    const char *done = "226 Transfer complete.\r\n";
                    send(client_fd, done, strlen(done), 0);
                } else {
                    const char *err = "425 Can't open data connection.\r\n";
                    send(client_fd, err, strlen(err), 0);
                }
                fclose(f);
                if (data_client >= 0) {
                    switch_library_mark_dirty();
                    write_log("[SWITCH] FTP: library refresh requested after STOR '%s'\\n", fullp);
                }
            } else {
                const char *err = "550 Failed to open file for writing.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "APPE") == 0) {
            char fullp[768];
            ftp_resolve_path(v_cwd, arg_val, fullp, sizeof(fullp));
            char *sep = strrchr(fullp, '/');
            if (sep) {
                *sep = '\0';
                ftp_ensure_dir(fullp);
                *sep = '/';
            }
            FILE *f = fopen(fullp, "ab");
            if (f) {
                const char *res = "150 Ok to send data.\r\n";
                send(client_fd, res, strlen(res), 0);
                int data_client = ftp_accept_data(&pasv_fd);
                if (data_client >= 0) {
                    char *file_buf = (char*)malloc(64 * 1024);
                    if (file_buf) {
                        int rb;
                        while (s_switch_ftp_running && (rb = recv(data_client, file_buf, 64 * 1024, 0)) > 0) {
                            fwrite(file_buf, 1, rb, f);
                        }
                        free(file_buf);
                    }
                    close(data_client);
                    const char *done = "226 Transfer complete.\r\n";
                    send(client_fd, done, strlen(done), 0);
                } else {
                    const char *err = "425 Can't open data connection.\r\n";
                    send(client_fd, err, strlen(err), 0);
                }
                fclose(f);
                if (data_client >= 0) {
                    switch_library_mark_dirty();
                    write_log("[SWITCH] FTP: library refresh requested after APPE '%s'\\n", fullp);
                }
            } else {
                const char *err = "550 Failed to open file for writing.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "RNFR") == 0) {
            ftp_resolve_path(v_cwd, arg_val, rnfr_path, sizeof(rnfr_path));
            struct stat st;
            if (stat(rnfr_path, &st) == 0) {
                const char *res = "350 File exists, ready for destination name.\r\n";
                send(client_fd, res, strlen(res), 0);
            } else {
                rnfr_path[0] = '\0';
                const char *err = "550 File not found.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "RNTO") == 0) {
            if (rnfr_path[0] == '\0') {
                const char *err = "503 Bad sequence of commands.\r\n";
                send(client_fd, err, strlen(err), 0);
            } else {
                char rnto_path[768];
                ftp_resolve_path(v_cwd, arg_val, rnto_path, sizeof(rnto_path));
                if (rename(rnfr_path, rnto_path) == 0) {
                    rnfr_path[0] = '\0';
                    const char *res = "250 Rename successful.\r\n";
                    send(client_fd, res, strlen(res), 0);
                    switch_library_mark_dirty();
                } else {
                    rnfr_path[0] = '\0';
                    const char *err = "550 Rename failed.\r\n";
                    send(client_fd, err, strlen(err), 0);
                }
            }
        } else if (strcasecmp(cmd, "DELE") == 0) {
            char fullp[768];
            ftp_resolve_path(v_cwd, arg_val, fullp, sizeof(fullp));
            if (remove(fullp) == 0) {
                const char *res = "250 File deleted.\r\n";
                send(client_fd, res, strlen(res), 0);
                switch_library_mark_dirty();
            } else {
                const char *err = "550 Failed to delete file.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "MKD") == 0 || strcasecmp(cmd, "XMKD") == 0) {
            char fullp[768];
            ftp_resolve_path(v_cwd, arg_val, fullp, sizeof(fullp));
            if (mkdir(fullp, 0777) == 0) {
                char res[512];
                snprintf(res, sizeof(res), "257 \"%s\" created.\r\n", arg_val ? arg_val : "directory");
                send(client_fd, res, strlen(res), 0);
            } else {
                const char *err = "550 Failed to create directory.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "RMD") == 0 || strcasecmp(cmd, "XRMD") == 0) {
            char fullp[768];
            ftp_resolve_path(v_cwd, arg_val, fullp, sizeof(fullp));
            if (rmdir(fullp) == 0) {
                const char *res = "250 Directory removed.\r\n";
                send(client_fd, res, strlen(res), 0);
            } else {
                const char *err = "550 Failed to remove directory.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "SIZE") == 0) {
            char fullp[768];
            ftp_resolve_path(v_cwd, arg_val, fullp, sizeof(fullp));
            struct stat st;
            if (stat(fullp, &st) == 0 && S_ISREG(st.st_mode)) {
                char res[128];
                snprintf(res, sizeof(res), "213 %llu\r\n", (unsigned long long)st.st_size);
                send(client_fd, res, strlen(res), 0);
            } else {
                const char *err = "550 Could not get file size.\r\n";
                send(client_fd, err, strlen(err), 0);
            }
        } else if (strcasecmp(cmd, "QUIT") == 0) {
            const char *res = "221 Goodbye.\r\n";
            send(client_fd, res, strlen(res), 0);
            break;
        } else {
            const char *res = "502 Command not implemented.\r\n";
            send(client_fd, res, strlen(res), 0);
        }
    }
    if (pasv_fd >= 0) close(pasv_fd);
    close(client_fd);
    switch_ftp_unregister_client(client_fd);
    return NULL;
}

static void* switch_ftp_thread_func(void *arg) {
    (void)arg;
    while (s_switch_ftp_running && s_switch_server_fd >= 0) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(s_switch_server_fd, &readfds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 100000;
        int sret = select(s_switch_server_fd + 1, &readfds, NULL, NULL, &tv);
        if (sret <= 0 || !s_switch_ftp_running) {
            continue;
        }

        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(s_switch_server_fd, (struct sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) {
            continue;
        }

        FtpClientContext *ctx = (FtpClientContext*)malloc(sizeof(FtpClientContext));
        if (ctx) {
            ctx->client_fd = client_fd;
            pthread_t client_tid;
            if (pthread_create(&client_tid, NULL, switch_ftp_client_session, ctx) == 0) {
                pthread_detach(client_tid);
            } else {
                free(ctx);
                close(client_fd);
            }
        } else {
            close(client_fd);
        }
    }
    return NULL;
}

int switch_ftp_start(void) {
    if (s_switch_ftp_running) return 0;
    mkdir("./screenshots", 0777);
    mkdir("./saves", 0777);
    mkdir("./roms", 0777);
    mkdir("./conf", 0777);
    mkdir("./thumbs", 0777);
    mkdir("./kickstarts", 0777);
    mkdir("./tmp", 0777);
    switch_ftp_refresh_ip();
    s_switch_server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (s_switch_server_fd < 0) return -1;
    int opt = 1;
    setsockopt(s_switch_server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = INADDR_ANY;
    serv_addr.sin_port = htons(s_switch_ftp_port);
    if (bind(s_switch_server_fd, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        close(s_switch_server_fd);
        s_switch_server_fd = -1;
        return -1;
    }
    listen(s_switch_server_fd, 4);
    s_switch_ftp_running = 1;
    pthread_create(&s_switch_ftp_thread, NULL, switch_ftp_thread_func, NULL);
    return 0;
}

void switch_ftp_stop(void) {
    if (!s_switch_ftp_running) return;
    s_switch_ftp_running = 0;
    if (s_switch_server_fd >= 0) {
        shutdown(s_switch_server_fd, SHUT_RDWR);
        close(s_switch_server_fd);
        s_switch_server_fd = -1;
    }
    pthread_mutex_lock(&s_switch_clients_mutex);
    for (int i = 0; i < MAX_FTP_CLIENTS; i++) {
        if (s_switch_client_fds[i] >= 0) {
            shutdown(s_switch_client_fds[i], SHUT_RDWR);
            close(s_switch_client_fds[i]);
            s_switch_client_fds[i] = -1;
        }
    }
    pthread_mutex_unlock(&s_switch_clients_mutex);
    pthread_join(s_switch_ftp_thread, NULL);
    SDL_Delay(50);
}

int switch_ftp_is_running(void) { return s_switch_ftp_running; }
void switch_ftp_get_ip(char *buf, size_t sz) { if (buf && sz) snprintf(buf, sz, "%s", s_switch_ftp_ip); }
int switch_ftp_get_port(void) { return s_switch_ftp_port; }

static inline int vita_ftp_start(void) { return switch_ftp_start(); }
static inline void vita_ftp_stop(void) { switch_ftp_stop(); }
static inline int vita_ftp_is_running(void) { return switch_ftp_is_running(); }
static inline void vita_ftp_get_ip(char *buf, size_t sz) { switch_ftp_get_ip(buf, sz); }
static inline int vita_ftp_get_port(void) { return switch_ftp_get_port(); }
static inline int vita_cover_download(const char *n, char *o, size_t s) { (void)o; (void)s; return cover_mgr_download(n); }
#include <dirent.h>
#include <sys/stat.h>

extern char uae4all_image_file0[256];
extern char uae4all_image_file1[256];
extern char uae4all_image_file2[256];
extern char uae4all_image_file3[256];
extern char uae4all_hard_file0[256];
extern char uae4all_hard_file1[256];
extern char uae4all_hard_file2[256];
extern char uae4all_hard_file3[256];
extern char uae4all_hard_dir[256];
extern int uae4all_hard_file_ro[4];
extern int mainMenu_bootHD;
extern char currentDir[300];
extern char launchDir[300];
extern int saveAdfDir(void);
extern int mainMenu_drives;
extern int nr_drives;
extern int mainMenu_floppyspeed;
extern int mainMenu_CPU_model;
extern int mainMenu_chipset;
extern int mainMenu_chipMemory;
extern int mainMenu_slowMemory;
extern int mainMenu_fastMemory;
extern int mainMenu_rtgMemory;
extern int kickstart;
extern int bReloadKickstart;
extern int uae4all_init_rom(const char *romfile);
extern const char *kickstarts_rom_names[];
extern const char *extended_rom_names[];
extern char romfile[256];
extern char extfile[256];
extern int mainMenu_shader;
extern int mainMenu_ntsc;
extern int mainMenu_showStatus;
extern int mainMenu_leftStickMouse;
extern int mainMenu_touchControls;
extern int mainMenu_autofire;
extern int mainMenu_autofireRate;
extern bool switch_autofire;
extern int mainMenu_pinballMode;
extern int moveY;
extern int mainMenu_soundStereo;
extern int mainMenu_soundStereoSep;
extern int mainMenu_diskSoundVolume;
extern void disk_sound_set_volume(int percent);
extern unsigned int sound_rate;
extern int saveMenu_n_savestate;
extern char *savestate_filename;
extern char *screenshot_filename;
extern int savestate_state;
extern int presetModeId;
extern int mainMenu_frameskip;
extern int mainMenu_floppyWriteProtect[4];
extern int mainMenu_cycleExact;
extern int mainMenu_joyPort;
extern int mainMenu_singleJoycons;
extern int mainMenu_numPlayers;
extern void update_joycon_mode(void);
extern int mainMenu_mouseEmulation;
extern int mainMenu_deadZone;
extern int mainMenu_scanlines;
extern int mainMenu_autosave;
extern char mainMenu_whdload_args[256];
extern void disk_set_write_protect(int num, int enabled);
extern int disk_get_write_protect(int num);
extern int mainMenu_cutLeft;
extern int mainMenu_cutRight;
extern int mainMenu_footerSize;
extern int mainMenu_screenOffsetY;
extern int mainMenu_screenOffsetX;
extern int mainMenu_autoCrop;
extern void switch_reset_autocrop(void);
extern int visibleAreaWidth;
extern int mainMenu_displayHires;
extern int mainMenu_case;
extern int emulating;
extern int kickstart_warning;
extern volatile int vita_screenshot_request;
extern int mainMenu_sound;
extern int mainMenu_CPU_speed;
extern int mainMenu_spriteCollisions;
extern int mainMenu_customControls;
extern int mainMenu_custom_currentlyEditingControllerNr;
extern int mainMenu_custom_controlSet;
extern int mainMenu_custom_up[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_down[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_left[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_right[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_stickup[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_stickdown[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_stickleft[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_stickright[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_A[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_B[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_X[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_Y[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_L[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_R[MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_up[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_down[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_left[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_right[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_stickup[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_stickdown[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_stickleft[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_stickright[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_A[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_B[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_X[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_Y[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_L[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_customPreset_R[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS];
extern int mainMenu_mouseMultiplier;
extern int mainMenu_mouseDevice;
extern int mainMenu_mouseAcceleration;
extern int mainMenu_mouseSlowFactor;
extern int mainMenu_mouseSlowButton;
extern int mainMenu_mouseFastFactor;
extern int mainMenu_mouseFastButton;
extern int mainMenu_mouseSwapButtons;
extern int mainMenu_vkbdLanguage;
extern int mainMenu_vkbdStyle;
extern int mainMenu_vkbdTransparency;
extern int mainMenu_vkbdPosition;
extern char config_load_filename[300];
extern char save_import_filename[300];
extern int saveconfig(int general);
extern const char *config_save_as_name;
extern void loadconfig(int general);
extern void SetDefaultMenuSettings(int general);
extern void remap_custom_controls(void);
extern void mapback_custom_controls(void);
extern void check_all_prefs(void);
extern void update_display(void);
extern void getChanges(void);
extern int mainMenu_displayAuto;
extern void switch_auto_unblock(void);
extern int mainMenu_libraryAutoScan;
extern int mainMenu_swapAB;
extern void switch_reset_auto_display_scaling(void);
extern int create_configfilename(char *dest, char *basename, int fromDir);
extern int has_media_config(int media_type);
extern volatile int vita_cover_shot_request;
#include "switch_kbd.h"
static char s_view_kbd_buf[512] = "";
static char *kbdswitch_get_str(char *title, const char *initial_text, int maxLen, int multiline)
{
    s_view_kbd_buf[0] = '\0';
    kbdswitch_get(title, initial_text, maxLen < 511 ? maxLen : 511, multiline, s_view_kbd_buf);
    return s_view_kbd_buf;
}
static int kbdvita_start(char *title, const char *initial_text, int maxLen, int multiline)
{
    (void)title; (void)initial_text; (void)maxLen; (void)multiline;
    return 0;
}
extern void stateFilenameToThumbFilename(char *src, char *dst);
extern void make_savestate_filenames(char *save, char *thumb);
extern int vkbd_init(void);
extern void vkbd_quit(void);

typedef struct {
    int id;
    const char *name;
} CustomActionInfo;

static const CustomActionInfo s_custom_actions[] = {
    { 0, "None (Disabled)" },
    { -3, "Joy Fire 1 (Primary)" },
    { -4, "Joy Fire 2 (Secondary)" },
    { -5, "Joy UP (Jump)" },
    { -6, "Joy DOWN" },
    { -7, "Joy LEFT" },
    { -8, "Joy RIGHT" },
    { -1, "Mouse Left Click" },
    { -2, "Mouse Right Click" },
    { -25, "Slow Down Mouse (Hold)" },
    { -26, "Speed Up Mouse (Hold)" },
    { -27, "Quick Save State" },
    { -28, "Quick Load State" },
    { -9, "Joy 2 UP" },
    { -10, "Joy 2 DOWN" },
    { -11, "Joy 2 LEFT" },
    { -12, "Joy 2 RIGHT" },
    { -13, "Joy 3 Fire 1" },
    { -14, "Joy 3 Fire 2" },
    { -15, "Joy 3 UP" },
    { -16, "Joy 3 DOWN" },
    { -17, "Joy 3 LEFT" },
    { -18, "Joy 3 RIGHT" },
    { -19, "Joy 4 Fire 1" },
    { -20, "Joy 4 Fire 2" },
    { -21, "Joy 4 UP" },
    { -22, "Joy 4 DOWN" },
    { -23, "Joy 4 LEFT" },
    { -24, "Joy 4 RIGHT" },
    { 23, "Amiga SPACE" },
    { 26, "Amiga RETURN" },
    { 27, "Amiga ESCAPE" },
    { 24, "Amiga BACKSPACE" },
    { 25, "Amiga TAB" },
    { 37, "Amiga HELP" },
    { 28, "Amiga DELETE" },
    { 29, "Amiga Left SHIFT" },
    { 30, "Amiga Right SHIFT" },
    { 31, "Amiga CAPS LOCK" },
    { 32, "Amiga CTRL" },
    { 33, "Amiga Left ALT" },
    { 34, "Amiga Right ALT" },
    { 35, "Amiga Left AMIGA" },
    { 36, "Amiga Right AMIGA" },
    { 1, "Amiga Arrow UP" },
    { 2, "Amiga Arrow DOWN" },
    { 3, "Amiga Arrow LEFT" },
    { 4, "Amiga Arrow RIGHT" },
    { 87, "Amiga F1" },
    { 88, "Amiga F2" },
    { 89, "Amiga F3" },
    { 90, "Amiga F4" },
    { 91, "Amiga F5" },
    { 92, "Amiga F6" },
    { 93, "Amiga F7" },
    { 94, "Amiga F8" },
    { 95, "Amiga F9" },
    { 96, "Amiga F10" },
    { 77, "Amiga 1" },
    { 78, "Amiga 2" },
    { 79, "Amiga 3" },
    { 80, "Amiga 4" },
    { 81, "Amiga 5" },
    { 82, "Amiga 6" },
    { 83, "Amiga 7" },
    { 84, "Amiga 8" },
    { 85, "Amiga 9" },
    { 86, "Amiga 0" },
    { 51, "Amiga A" },
    { 52, "Amiga B" },
    { 53, "Amiga C" },
    { 54, "Amiga D" },
    { 55, "Amiga E" },
    { 56, "Amiga F" },
    { 57, "Amiga G" },
    { 58, "Amiga H" },
    { 59, "Amiga I" },
    { 60, "Amiga J" },
    { 61, "Amiga K" },
    { 62, "Amiga L" },
    { 63, "Amiga M" },
    { 64, "Amiga N" },
    { 65, "Amiga O" },
    { 66, "Amiga P" },
    { 67, "Amiga Q" },
    { 68, "Amiga R" },
    { 69, "Amiga S" },
    { 70, "Amiga T" },
    { 71, "Amiga U" },
    { 72, "Amiga V" },
    { 73, "Amiga W" },
    { 74, "Amiga X" },
    { 75, "Amiga Y" },
    { 76, "Amiga Z" },
    { 5, "Numpad 0" },
    { 6, "Numpad 1" },
    { 7, "Numpad 2" },
    { 8, "Numpad 3" },
    { 9, "Numpad 4" },
    { 10, "Numpad 5" },
    { 11, "Numpad 6" },
    { 12, "Numpad 7" },
    { 13, "Numpad 8" },
    { 14, "Numpad 9" },
    { 15, "Numpad ENTER" },
    { 16, "Numpad /" },
    { 17, "Numpad *" },
    { 18, "Numpad -" },
    { 19, "Numpad +" },
    { 20, "Numpad DEL" },
    { 21, "Numpad (" },
    { 22, "Numpad )" },
    { 38, "Amiga [" },
    { 39, "Amiga ]" },
    { 40, "Amiga ;" },
    { 41, "Amiga ," },
    { 42, "Amiga ." },
    { 43, "Amiga /" },
    { 44, "Amiga \\" },
    { 45, "Amiga '" },
    { 46, "Amiga #" },
    { 47, "Amiga <>" },
    { 48, "Amiga `" },
    { 49, "Amiga -" },
    { 50, "Amiga =" }
};

static const int s_num_custom_actions = sizeof(s_custom_actions) / sizeof(s_custom_actions[0]);

static const char *vita_get_custom_action_name(int action_id)
{
    for (int i = 0; i < s_num_custom_actions; i++) {
        if (s_custom_actions[i].id == action_id)
            return s_custom_actions[i].name;
    }
    return "Custom / None";
}

static int vita_cycle_custom_action(int current_id, int direction)
{
    int current_idx = 0;
    for (int i = 0; i < s_num_custom_actions; i++) {
        if (s_custom_actions[i].id == current_id) {
            current_idx = i;
            break;
        }
    }
    current_idx = (current_idx + direction + s_num_custom_actions) % s_num_custom_actions;
    return s_custom_actions[current_idx].id;
}

static bool vita_copy_file(const char *src_path, const char *dst_path)
{
    if (!src_path || !dst_path || src_path[0] == '\0' || dst_path[0] == '\0') return false;
    FILE *src = fopen(src_path, "rb");
    if (!src) return false;
    FILE *dst = fopen(dst_path, "wb");
    if (!dst) {
        fclose(src);
        return false;
    }
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), src)) > 0) {
        fwrite(buf, 1, n, dst);
    }
    fclose(src);
    fclose(dst);
    return true;
}

static void copy_drive_path(char *destination, const char *source)
{
    if (!destination) return;
    if (!source) {
        destination[0] = '\0';
        return;
    }
    strncpy(destination, source, 255);
    destination[255] = '\0';
}

static const char *get_filename_only(const char *path)
{
    if (!path || path[0] == '\0') return "Empty (Press A to insert)";
    const char *p = strrchr(path, '/');
    if (p) return p + 1;
    p = strrchr(path, '\\');
    if (p) return p + 1;
    return path;
}

char s_lib_rom_dir[512] = "";

void lib_load_rom_dir(void)
{
    if (s_lib_rom_dir[0] != '\0')
        return;
    char conf_path[512];
    if (launchDir[0] != '\0' && strcmp(launchDir, ".") != 0) {
        snprintf(conf_path, sizeof(conf_path), "%s/conf/romdir.conf", launchDir);
    } else {
        snprintf(conf_path, sizeof(conf_path), "./conf/romdir.conf");
    }
    FILE *f = fopen(conf_path, "rt");
    if (!f) {
        f = fopen("./conf/romdir.conf", "rt");
    }
    if (f) {
        if (fgets(s_lib_rom_dir, sizeof(s_lib_rom_dir), f)) {
            char *p = s_lib_rom_dir + strlen(s_lib_rom_dir) - 1;
            while (p >= s_lib_rom_dir && (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t' || *p == '/')) {
                *p = '\0';
                p--;
            }
        }
        fclose(f);
    }
    if (s_lib_rom_dir[0] == '\0') {
        strncpy(s_lib_rom_dir, "./roms", sizeof(s_lib_rom_dir) - 1);
        s_lib_rom_dir[sizeof(s_lib_rom_dir) - 1] = '\0';
    }
}

void switch_load_rom_dir_if_needed(void)
{
    lib_load_rom_dir();
}

void lib_save_rom_dir(void)
{
    char conf_path[512];
    if (launchDir[0] != '\0' && strcmp(launchDir, ".") != 0) {
        char dir_buf[512];
        snprintf(dir_buf, sizeof(dir_buf), "%s/conf", launchDir);
        ftp_ensure_dir(dir_buf);
        snprintf(conf_path, sizeof(conf_path), "%s/conf/romdir.conf", launchDir);
    } else {
        snprintf(conf_path, sizeof(conf_path), "./conf/romdir.conf");
    }
    mkdir("./conf", 0777);
    FILE *f = fopen(conf_path, "wt");
    if (!f) {
        f = fopen("./conf/romdir.conf", "wt");
    }
    if (f) {
        fputs(s_lib_rom_dir, f);
        fputc('\n', f);
        fclose(f);
    }
}

static int vita_load_kickstart(const char *path)
{
    if (uae4all_init_rom(path) == -1) {
        kickstart_warning = 1;
        write_log("[VITA] Kickstart load failed: %s\n", path ? path : "");
        switch_show_message_box("Kickstart Missing", "The selected Kickstart ROM could not be opened.", "OK (A)");
        return 0;
    }
    kickstart_warning = 0;
    write_log("[VITA] Kickstart loaded: %s\n", path ? path : "");
    return 1;
}

static const char *vita_kickstart_aliases[KICKSTART_ROM_COUNT][8] = {
    { "kick12.rom", "kick33180.A500", "amiga-os-120.rom", "kick1.2.rom", NULL },
    { "kick13.rom", "kick34005.A500", "amiga-os-130.rom", "kick1.3.rom", "kick.rom", NULL },
    { "kick20.rom", "kick37175.A500", "amiga-os-204.rom", "kick204.rom", "kick2.04.rom", NULL },
    { "kick31.rom", "kick40068.A1200", "amiga-os-310-a1200.rom", "kick3.1.rom", NULL },
    { "kickcustom.rom", "custom.rom", NULL },
    { "aros-amiga-m68k-rom.bin", "aros.rom", NULL },
    { "kick40060.CD32", "amiga-os-310-cd32.rom", "Kickstart-v3.1-rev40.60-1993-Commodore-CD32.rom", NULL },
    { "kick31034.A1000", "amiga-os-110-ntsc.rom", NULL },
    { "kick32034.A1000", "amiga-os-110-pal.rom", NULL },
    { "kick33180.A500", "amiga-os-120.rom", "kick12.rom", "kick1.2.rom", NULL },
    { "kick37175.A500", "amiga-os-204.rom", "kick20.rom", "kick204.rom", NULL },
    { "kick37350.A600", "amiga-os-205-a600.rom", "kick205.rom", "kick2.05.rom", "kick600.rom", "kick20.rom", NULL },
    { "kick40063.A600", "amiga-os-310-a600.rom", "kick31.rom", "kick40068.A1200", NULL },
    { "kick39106.A1200", "amiga-os-300-a1200.rom", "kick30.rom", "kick3.0.rom", NULL },
    { "kick40068.A1200", "amiga-os-310-a1200.rom", "kick31.rom", "kick3.1.rom", NULL },
    { "kick39106.A4000", "amiga-os-300-a4000.rom", "kick30.rom", NULL },
    { "kick40068.A4000", "amiga-os-310-a4000.rom", "kick31.rom", NULL },
    { "kick13.rom", "amiga-os-130.rom", "kick34005.A500", "kick1.3.rom", NULL }
};

static int s_ks_avail_cache[KICKSTART_ROM_COUNT];
static bool s_ks_cache_valid = false;

void switch_invalidate_kickstart_cache(void)
{
    s_ks_cache_valid = false;
}

static int switch_collect_kickstart_dirs(char dirs[][512], int max_dirs)
{
    lib_load_rom_dir();
    char custom_k1[512];
    char custom_k2[512];
    char launch_k1[512];
    char launch_k2[512];
    snprintf(custom_k1, sizeof(custom_k1), "%s/kickstarts", s_lib_rom_dir);
    snprintf(custom_k2, sizeof(custom_k2), "%s", s_lib_rom_dir);
    snprintf(launch_k1, sizeof(launch_k1), "%s/kickstarts", launchDir);
    snprintf(launch_k2, sizeof(launch_k2), "%s", launchDir);

    const char *raw_dirs[] = {
        custom_k1,
        custom_k2,
        launch_k1,
        launch_k2,
        "./kickstarts",
        "./roms/kickstarts",
        "./roms",
        "./data/kickstarts",
        "./data",
        "./uae4all/kickstarts",
        "./uae4all",
        "./uae4all2/kickstarts",
        "./uae4all2",
        "./uae4all2hd/kickstarts",
        "./uae4all2hd",
        "/switch/uae4all/kickstarts",
        "/switch/uae4all",
        "/switch/uae4all/roms",
        "/switch/uae4all2/kickstarts",
        "/switch/uae4all2",
        "/switch/uae4all2/roms",
        "/switch/uae4all2hd/kickstarts",
        "/switch/uae4all2hd",
        "/switch/uae4all2hd/roms",
        "/switch/amiganexus/kickstarts",
        "/switch/amiganexus",
        "/uae4all/kickstarts",
        "/uae4all",
        "/uae4all2/kickstarts",
        "/uae4all2",
        "/uae4all2hd/kickstarts",
        "/uae4all2hd",
        "sdmc:/switch/uae4all/kickstarts",
        "sdmc:/switch/uae4all",
        "sdmc:/switch/uae4all2/kickstarts",
        "sdmc:/switch/uae4all2",
        "sdmc:/switch/uae4all2hd/kickstarts",
        "sdmc:/switch/uae4all2hd",
        "sdmc:/switch/amiganexus/kickstarts",
        "sdmc:/uae4all/kickstarts",
        "sdmc:/uae4all2hd/kickstarts",
        "kickstarts",
        "roms/kickstarts",
        "romfs:/kickstarts",
        "romfs:",
        NULL
    };

    int count = 0;
    for (int d = 0; raw_dirs[d] && count < max_dirs; d++) {
        const char *cand = raw_dirs[d];
        if (!cand || cand[0] == '\0' || strcmp(cand, "/kickstarts") == 0)
            continue;
        bool dup = false;
        for (int e = 0; e < count; e++) {
            if (strcmp(dirs[e], cand) == 0) {
                dup = true;
                break;
            }
        }
        if (dup) continue;
        strncpy(dirs[count], cand, 511);
        dirs[count][511] = '\0';
        count++;
    }
    return count;
}

static int switch_expected_kickstart_size(int index)
{
    if (index == 0 || index == 1 || index == 17)
        return 262144;
    if (index == 4 || index == 5 || index == 6)
        return 0;
    return 524288;
}

static int switch_index_needs_aga(int index)
{
    return (index == 3 || index == 6 || index == 13 || index == 14 ||
            index == 15 || index == 16) ? 1 : 0;
}

static int switch_kickstart_file_ok(const char *path, int expected_size, int need_aga, int need_cd32)
{
    if (!path || !path[0])
        return 0;
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    unsigned char h[16];
    int got = (fread(h, 1, sizeof(h), f) == sizeof(h));
    long sz = -1;
    if (fseek(f, 0, SEEK_END) == 0)
        sz = ftell(f);
    fclose(f);
    if (sz < 0)
        return 0;
    if (expected_size > 0 && (sz < expected_size || sz > (long)expected_size + 4096))
        return 0;
    if (expected_size == 0 && sz < 262144)
        return 0;
    int ver = 0;
    int rev = 0;
    if (got) {
        ver = (int)(((unsigned int)h[12] << 8) | h[13]);
        rev = (int)(((unsigned int)h[14] << 8) | h[15]);
    }
    if (need_cd32) {
        if (!got)
            return 0;
        if ((ver != 40 || rev != 60) && memcmp(h, "AMIROMTYPE1", 11) != 0)
            return 0;
        return 1;
    }
    if (need_aga) {
        if (!got)
            return 1;
        if (ver == 0 && rev == 0)
            return 1;
        int aga = (ver >= 45) || (ver == 40 && (rev == 68 || rev == 70)) || (ver == 39 && rev == 106);
        if (!aga)
            return 0;
    }
    return 1;
}

int switch_kickstart_compatible(const char *path, int index)
{
    return switch_kickstart_file_ok(path, switch_expected_kickstart_size(index), switch_index_needs_aga(index), index == 6);
}

static int switch_find_kickstart_in_dirs(char dirs[][512], int dir_count, const char *filename, char *out_path, size_t out_sz, int expected_size, int need_aga, int need_cd32)
{
    if (!filename || filename[0] == '\0')
        return 0;
    for (int d = 0; d < dir_count; d++) {
        char candidate[512];
        snprintf(candidate, sizeof(candidate), "%s/%s", dirs[d], filename);
        FILE *file = fopen(candidate, "rb");
        if (file) {
            fclose(file);
            if (!switch_kickstart_file_ok(candidate, expected_size, need_aga, need_cd32))
                continue;
            if (out_path && out_sz > 0) {
                strncpy(out_path, candidate, out_sz - 1);
                out_path[out_sz - 1] = '\0';
            }
            return 1;
        }
    }
    return 0;
}

static int switch_probe_kickstart_index(int index)
{
    if (index < 0 || index >= KICKSTART_ROM_COUNT)
        return 0;

    char dirs[48][512];
    int dir_count = switch_collect_kickstart_dirs(dirs, 48);

    int expected = switch_expected_kickstart_size(index);
    int need_aga = switch_index_needs_aga(index);
    for (int i = 0; i < 8 && vita_kickstart_aliases[index][i]; i++) {
        if (switch_find_kickstart_in_dirs(dirs, dir_count, vita_kickstart_aliases[index][i], NULL, 0, expected, need_aga, index == 6))
            return 1;
    }
    if (kickstarts_rom_names[index] && kickstarts_rom_names[index][0]) {
        if (switch_find_kickstart_in_dirs(dirs, dir_count, kickstarts_rom_names[index], NULL, 0, expected, need_aga, index == 6))
            return 1;
    }
    return 0;
}

int switch_kickstart_available(int index)
{
    if (index < 0 || index >= KICKSTART_ROM_COUNT)
        return 0;
    if (!s_ks_cache_valid) {
        for (int i = 0; i < KICKSTART_ROM_COUNT; i++)
            s_ks_avail_cache[i] = switch_probe_kickstart_index(i);
        s_ks_cache_valid = true;
    }
    return s_ks_avail_cache[index];
}

int switch_set_kickstart(int index, int load_rom)
{
    if (index < 0 || index >= KICKSTART_ROM_COUNT)
        return 0;

    char dirs[48][512];
    int dir_count = switch_collect_kickstart_dirs(dirs, 48);

    int found = 0;
    int expected = switch_expected_kickstart_size(index);
    int need_aga = switch_index_needs_aga(index);
    romfile[0] = '\0';
    for (int i = 0; i < 8 && vita_kickstart_aliases[index][i]; i++) {
        if (switch_find_kickstart_in_dirs(dirs, dir_count, vita_kickstart_aliases[index][i], romfile, sizeof(romfile), expected, need_aga, index == 6)) {
            found = 1;
            break;
        }
    }
    if (!found && kickstarts_rom_names[index] && kickstarts_rom_names[index][0]) {
        if (switch_find_kickstart_in_dirs(dirs, dir_count, kickstarts_rom_names[index], romfile, sizeof(romfile), expected, need_aga, index == 6))
            found = 1;
    }

    if (found) {
        char rom_dir[512];
        strncpy(rom_dir, romfile, sizeof(rom_dir) - 1);
        rom_dir[sizeof(rom_dir) - 1] = '\0';
        char *sl = strrchr(rom_dir, '/');
        if (sl) {
            *sl = '\0';
            char key_cand[512];
            snprintf(key_cand, sizeof(key_cand), "%s/rom.key", rom_dir);
            FILE *kf = fopen(key_cand, "rb");
            if (kf) {
                fclose(kf);
                strncpy(romkeyfile, key_cand, 255);
                romkeyfile[255] = '\0';
            } else {
                char found_key[256] = "";
                if (switch_find_kickstart_in_dirs(dirs, dir_count, "rom.key", found_key, sizeof(found_key), 0, 0, 0)) {
                    strncpy(romkeyfile, found_key, 255);
                    romkeyfile[255] = '\0';
                }
            }
        }
    }

    extfile[0] = '\0';
    if (extended_rom_names[index][0] != '\0') {
        if (!switch_find_kickstart_in_dirs(dirs, dir_count, extended_rom_names[index], extfile, sizeof(extfile), 0, 0, 0)) {
            snprintf(extfile, sizeof(extfile), "%s/kickstarts/%s", launchDir, extended_rom_names[index]);
        }
    }

    if (!found) {
        snprintf(romfile, sizeof(romfile), "%s/kickstarts/%s", launchDir, kickstarts_rom_names[index]);
        kickstart_warning = 1;
        write_log("[VITA] Kickstart unavailable: %s\n", romfile);
        return 0;
    }
    if (load_rom)
        return vita_load_kickstart(romfile);
    kickstart_warning = 0;
    return 1;
}

int switch_select_kickstart_with_fallback(int preferred)
{
    if (switch_set_kickstart(preferred, 0))
        return 1;
    static const int fallback_3x[] = { 3, 13, 14, 15, 16, 2, 11, 1 };
    int count = (int)(sizeof(fallback_3x) / sizeof(fallback_3x[0]));
    for (int i = 0; i < count; i++) {
        int cand = fallback_3x[i];
        if (cand == preferred)
            continue;
        if (switch_set_kickstart(cand, 0)) {
            kickstart = cand;
            return 1;
        }
    }
    return 0;
}

void switch_sync_hardware_for_kickstart(int ks_idx)
{
    bool needs_020 = (ks_idx == 3 || ks_idx == 5 || ks_idx == 6 ||
                      ks_idx == 13 || ks_idx == 14 || ks_idx == 15 || ks_idx == 16);
    bool needs_aga = (ks_idx == 3 || ks_idx == 6 ||
                      ks_idx == 13 || ks_idx == 14 || ks_idx == 15 || ks_idx == 16);
    bool needs_ecs = (ks_idx == 2 || ks_idx == 11 || ks_idx == 12);

    if (romfile[0] != '\0') {
        FILE *f = fopen(romfile, "rb");
        if (f) {
            unsigned char hdr[528];
            size_t n = fread(hdr, 1, sizeof(hdr), f);
            fclose(f);
            size_t off = 0;
            if (n >= 528 && hdr[0] == 0x00 && hdr[1] == 0x00 && hdr[512] == 0x11 && (hdr[513] == 0x11 || hdr[513] == 0x14))
                off = 512;
            if (n >= off + 16 && memcmp(hdr, "AMIROMTYPE1", 11) != 0 &&
                hdr[off] == 0x11 && (hdr[off + 1] == 0x11 || hdr[off + 1] == 0x14)) {
                unsigned ver = ((unsigned)hdr[off + 12] << 8) | hdr[off + 13];
                unsigned rev = ((unsigned)hdr[off + 14] << 8) | hdr[off + 15];
                if (ver >= 39 && !(ver == 40 && rev == 63)) {
                    needs_020 = true;
                    needs_aga = true;
                } else if (ver >= 36) {
                    needs_ecs = true;
                }
            }
        }
    }

    if (needs_020 && mainMenu_CPU_model < 1) {
        mainMenu_CPU_model = 1;
        UpdateCPUModelSettings();
    }
    if (needs_aga) {
        if ((mainMenu_chipset & 0x00ff) < 2) {
            mainMenu_chipset = (mainMenu_chipset & 0xff00) | 2;
            UpdateChipsetSettings();
        }
        if (mainMenu_chipMemory < 2) {
            mainMenu_chipMemory = 2;
            UpdateMemorySettings();
        }
    } else if (needs_ecs) {
        if ((mainMenu_chipset & 0x00ff) < 1) {
            mainMenu_chipset = (mainMenu_chipset & 0xff00) | 1;
            UpdateChipsetSettings();
        }
        if (mainMenu_chipMemory < 1) {
            mainMenu_chipMemory = 1;
            UpdateMemorySettings();
        }
    }
}

static int s_scroll_offset[SWITCH_SCREEN_COUNT] = { 0 };

static void switch_sync_list_scroll(SwitchMenuScreen screen, int selected, int total)
{
    if (total <= SWITCH_VISION_ROWS) {
        s_scroll_offset[screen] = 0;
        return;
    }
    int scr = s_scroll_offset[screen];
    if (selected < scr) scr = selected;
    if (selected >= scr + SWITCH_VISION_ROWS) scr = selected - SWITCH_VISION_ROWS + 1;
    if (scr > total - SWITCH_VISION_ROWS) scr = total - SWITCH_VISION_ROWS;
    if (scr < 0) scr = 0;
    s_scroll_offset[screen] = scr;
}

static int switch_handle_list_touch(SwitchInputState *input, int *selected, int scroll, int total, int *tapped_same)
{
    if (tapped_same) *tapped_same = 0;
    if (!input->touch_tap || total <= 0) return 0;

    float lx0 = SWITCH_VISION_LIST_X + SWITCH_VISION_LIST_PAD_X;
    float ly0 = SWITCH_VISION_LIST_Y + SWITCH_VISION_LIST_PAD_Y;
    float ly1 = ly0 + (float)SWITCH_VISION_ROWS * SWITCH_VISION_ROW_H;

    if (input->touch_x >= lx0 && input->touch_x <= lx0 + SWITCH_VISION_ITEM_W &&
        input->touch_y >= ly0 && input->touch_y < ly1) {
        int hit = scroll + (int)((input->touch_y - ly0) / SWITCH_VISION_ROW_H);
        if (hit >= 0 && hit < total) {
            if (hit == *selected) {
                if (tapped_same) *tapped_same = 1;
            } else {
                *selected = hit;
            }
            return 1;
        }
    }
    return 0;
}

static int switch_hold_step(int frames)
{
    if (frames <= 8) return 0;
    if (frames <= 22) return 1;
    if (frames <= 40) return 2;
    if (frames <= 60) return 4;
    if (frames <= 90) return 6;
    return 10;
}

static void switch_handle_list_nav(
    SwitchMenuScreen screen,
    SwitchInputState *input,
    int *selected_item,
    int total_items,
    int page_step,
    int *out_activate,
    int *out_lr_dir,
    int *out_back)
{
    static int s_hold_up = 0;
    static int s_hold_down = 0;
    int activate = 0;
    int lr_dir = 0;
    int back = 0;

    if (*selected_item < 0) *selected_item = 0;
    if (total_items > 0 && *selected_item >= total_items) *selected_item = total_items - 1;
    if (total_items <= 0) *selected_item = 0;

    if (total_items > 0) {
        if (input->pressed & SWITCH_BTN_UP) {
            (*selected_item)--;
            if (*selected_item < 0) *selected_item = total_items - 1;
        }
        if (input->pressed & SWITCH_BTN_DOWN) {
            (*selected_item)++;
            if (*selected_item >= total_items) *selected_item = 0;
        }
        if (input->held & SWITCH_BTN_UP) {
            s_hold_up++;
            int step = switch_hold_step(s_hold_up);
            if (step > 0) {
                *selected_item -= step;
                while (*selected_item < 0) *selected_item += total_items;
            }
        } else {
            s_hold_up = 0;
        }
        if (input->held & SWITCH_BTN_DOWN) {
            s_hold_down++;
            int step = switch_hold_step(s_hold_down);
            if (step > 0) {
                *selected_item += step;
                while (*selected_item >= total_items) *selected_item -= total_items;
            }
        } else {
            s_hold_down = 0;
        }
        if (input->pressed & SWITCH_BTN_L) {
            if (page_step > 0) {
                *selected_item -= page_step;
                if (*selected_item < 0) *selected_item = 0;
            }
        }
        if (input->pressed & SWITCH_BTN_R) {
            if (page_step > 0) {
                *selected_item += page_step;
                if (*selected_item >= total_items) *selected_item = total_items - 1;
            }
        }
    }

    if (input->pressed & SWITCH_BTN_LEFT) lr_dir = -1;
    if (input->pressed & SWITCH_BTN_RIGHT) lr_dir = 1;
    if (input->pressed & SWITCH_BTN_A) activate = 1;
    if (input->pressed & SWITCH_BTN_B) back = 1;

    switch_sync_list_scroll(screen, *selected_item, total_items);
    int tapped_same = 0;
    if (switch_handle_list_touch(input, selected_item, s_scroll_offset[screen], total_items, &tapped_same)) {
        switch_sync_list_scroll(screen, *selected_item, total_items);
        if (tapped_same) activate = 1;
    }

    if (out_activate) *out_activate = activate;
    if (out_lr_dir) *out_lr_dir = lr_dir;
    if (out_back) *out_back = back;
}

static int s_hdf_mgr_slot = 0;
static int s_hdf_mgr_analyzed = -1;
static HdfInfo s_hdf_mgr_info;
static SwitchMenuScreen s_hdf_parent_screen = SWITCH_SCREEN_ADVANCED;
static SwitchMenuScreen s_whd_parent_screen = SWITCH_SCREEN_MEDIA;
static SwitchMenuScreen s_ftp_parent_screen = SWITCH_SCREEN_ADVANCED;
static const int s_hdf_create_sizes[] = { 32, 64, 128, 256, 512, 1024, 2048 };
#define HDF_CREATE_SIZE_COUNT ((int)(sizeof(s_hdf_create_sizes) / sizeof(s_hdf_create_sizes[0])))

static void hdf_create_blank_into_slot(int slot)
{
    int size_idx = s_hdf_mgr_slot;
    if (size_idx < 0 || size_idx >= HDF_CREATE_SIZE_COUNT) size_idx = 3;
    int size_mb = s_hdf_create_sizes[size_idx];

    char path[512];
    int n = 1;
    for (;;) {
        if (n == 1)
            snprintf(path, sizeof(path), "./data/blank_%dMB.hdf", size_mb);
        else
            snprintf(path, sizeof(path), "./data/blank_%dMB_%d.hdf", size_mb, n);
        FILE *test = fopen(path, "rb");
        if (!test)
            break;
        fclose(test);
        n++;
    }

    char err[256];
    err[0] = '\0';
    if (hdf_create_blank(path, (unsigned long)size_mb, err, sizeof(err)) != 0) {
        switch_show_message_box("HDF Creation Failed", err[0] ? err : "Unknown error", "OK (A)");
        return;
    }

    char *hdf_files[4] = { uae4all_hard_file0, uae4all_hard_file1, uae4all_hard_file2, uae4all_hard_file3 };
    int dst_slot = (slot >= 0 && slot < 4) ? slot : 0;
    switch_reset_media_state();
    strncpy(hdf_files[dst_slot], path, 255);
    hdf_files[dst_slot][255] = '\0';
    uae4all_hard_file_ro[dst_slot] = 0;
    make_hard_file_cfg_line(hdf_files[dst_slot]);
    mainMenu_whdload_game[0] = '\0';
    uae4all_hard_dir[0] = '\0';
    mainMenu_bootHD = 2;
    reset_hdConf();
    ApplyAutomaticGamePreset(1);
    switch_select_kickstart_with_fallback(kickstart);
    bReloadKickstart = 1;
    s_hdf_mgr_analyzed = -1;
    gui_update();

    char msg[320];
    snprintf(msg, sizeof(msg),
        "Blank %d MB HDF created and mounted in slot %d.\nFormat it from Workbench (e.g. via HD Toolbox) before use.",
        size_mb, dst_slot + 1);
    switch_show_message_box("Blank HDF Created", msg, "OK (A)");
}

void switch_view_floppy(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    static bool s_swap_active = false;
    static int s_btn_cooldown = 0;
    const int total_items = 9;
    if (s_btn_cooldown > 0) s_btn_cooldown--;
    for (int i = 0; i < 4; i++)
        disk_set_write_protect(i, mainMenu_floppyWriteProtect[i]);

    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_FLOPPY, input, selected_item, total_items, 4, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_ADVANCED);
        return;
    }

    char *drive_files[4] = { uae4all_image_file0, uae4all_image_file1, uae4all_image_file2, uae4all_image_file3 };

    if (lr_dir != 0) {
        if (*selected_item == 5) {
            static const int speeds[4] = { 100, 200, 400, 800 };
            int si = 0;
            for (int i = 0; i < 4; i++) if (speeds[i] == mainMenu_floppyspeed) si = i;
            mainMenu_floppyspeed = speeds[(si + lr_dir + 4) % 4];
        } else if (*selected_item == 6) {
            m3u_clear();
            char temp[256];
            strncpy(temp, uae4all_image_file0, 255); temp[255] = '\0';
            strncpy(uae4all_image_file0, uae4all_image_file1, 255); uae4all_image_file0[255] = '\0';
            strncpy(uae4all_image_file1, temp, 255); uae4all_image_file1[255] = '\0';
            s_swap_active = !s_swap_active;
            gui_update();
        } else if (*selected_item == 8) {
            mainMenu_diskSoundVolume += lr_dir * 5;
            if (mainMenu_diskSoundVolume < 0) mainMenu_diskSoundVolume = 0;
            if (mainMenu_diskSoundVolume > 100) mainMenu_diskSoundVolume = 100;
            disk_sound_set_volume(mainMenu_diskSoundVolume);
        }
    }

    if (activate) {
        if (*selected_item >= 1 && *selected_item <= 4) {
            int drv = *selected_item - 1;
            if (mainMenu_drives < drv + 1)
                mainMenu_drives = drv + 1;
            char new_file[512];
            new_file[0] = '\0';
            int res = switch_gui_run_browser(new_file, currentDir[0] ? currentDir : "./roms", drv);
            input->pressed = 0;
            s_btn_cooldown = 3;
            if (res == 1) {
                switch_unmount_cd32();
                if (drv == 0) {
                    const char *dot = strrchr(new_file, '.');
                    if (dot && strcasecmp(dot, ".m3u") == 0) {
                        m3u_load(new_file);
                    } else {
                        m3u_clear();
                        copy_drive_path(uae4all_image_file0, new_file);
                    }
                    mainMenu_whdload_game[0] = '\0';
                    uae4all_hard_dir[0] = '\0';
                    mainMenu_bootHD = 0;
                    reset_hdConf();
                } else {
                    copy_drive_path(drive_files[drv], new_file);
                }
                gui_update();
            } else if (res == 2) {
                if (drv == 0) m3u_clear();
                drive_files[drv][0] = '\0';
                gui_update();
            }
        } else if (*selected_item == 5) {
            if (mainMenu_floppyspeed == 100) mainMenu_floppyspeed = 200;
            else if (mainMenu_floppyspeed == 200) mainMenu_floppyspeed = 400;
            else if (mainMenu_floppyspeed == 400) mainMenu_floppyspeed = 800;
            else mainMenu_floppyspeed = 100;
        } else if (*selected_item == 6) {
            m3u_clear();
            char temp[256];
            strncpy(temp, uae4all_image_file0, 255); temp[255] = '\0';
            strncpy(uae4all_image_file0, uae4all_image_file1, 255); uae4all_image_file0[255] = '\0';
            strncpy(uae4all_image_file1, temp, 255); uae4all_image_file1[255] = '\0';
            s_swap_active = !s_swap_active;
            gui_update();
        } else if (*selected_item == 7) {
            m3u_clear();
            for (int i = 0; i < 4; i++) drive_files[i][0] = '\0';
            gui_update();
        } else if (*selected_item == 8) {
            mainMenu_diskSoundVolume = (mainMenu_diskSoundVolume >= 100) ? 0 : (mainMenu_diskSoundVolume + 25);
            disk_sound_set_volume(mainMenu_diskSoundVolume);
        }
    }

    if ((input->pressed & SWITCH_BTN_Y) && *selected_item >= 1 && *selected_item <= 4) {
        int drv = *selected_item - 1;
        if (drv == 0) m3u_clear();
        drive_files[drv][0] = '\0';
        gui_update();
    }

    if ((input->pressed & SWITCH_BTN_ZL) && s_btn_cooldown == 0 && *selected_item >= 1 && *selected_item <= 4) {
        int drv = *selected_item - 1;
        mainMenu_floppyWriteProtect[drv] = !mainMenu_floppyWriteProtect[drv];
        disk_set_write_protect(drv, mainMenu_floppyWriteProtect[drv]);
    }

    if (input->pressed & SWITCH_BTN_X) {
        if (uae4all_image_file0[0] != '\0') {
            mainMenu_whdload_game[0] = '\0';
            uae4all_hard_dir[0] = '\0';
            mainMenu_bootHD = 0;
            reset_hdConf();
            ApplyAutomaticGamePreset(0);
            switch_set_kickstart(kickstart, 0);
        }
        mainMenu_case = MAIN_MENU_CASE_RESET;
        return;
    }

    char r_df[4][80];
    for (int i = 0; i < 4; i++) {
        if (i == 0 && g_m3u.is_active)
            snprintf(r_df[i], sizeof(r_df[i]), "DF0 (M3U %d/%d)", g_m3u.current_disk + 1, g_m3u.disk_count);
        else
            snprintf(r_df[i], sizeof(r_df[i]), "DF%d: %s", i, get_filename_only(drive_files[i]));
    }
    char spd_val[40], vol_val[40];
    snprintf(spd_val, sizeof(spd_val), "%dx (%s)", mainMenu_floppyspeed / 100, mainMenu_floppyspeed == 100 ? "Standard" : "Turbo");
    snprintf(vol_val, sizeof(vol_val), "%d%%", mainMenu_diskSoundVolume);

    const char *titles[9] = {
        "< Back to Hub",
        r_df[0], r_df[1], r_df[2], r_df[3],
        "Floppy Speed",
        "Swap DF0 <-> DF1",
        "Eject All Disks",
        "Floppy Sound Volume"
    };
    const char *tags[9] = {
        "BACK",
        drive_files[0][0] ? (g_m3u.is_active ? "M3U" : "ADF") : "EMPTY",
        drive_files[1][0] ? "ADF" : "EMPTY",
        drive_files[2][0] ? "ADF" : "EMPTY",
        drive_files[3][0] ? "ADF" : "EMPTY",
        spd_val,
        s_swap_active ? "SWP" : "--",
        "EJECT",
        vol_val
    };

    switch_draw_vision_frame("FLOPPY");
    int scr = s_scroll_offset[SWITCH_SCREEN_FLOPPY];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        bool wp = (i >= 1 && i <= 4) ? (mainMenu_floppyWriteProtect[i - 1] != 0) : false;
        switch_draw_vision_row(slot, titles[i], tags[i], *selected_item == i, i == 0, wp);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "FLOPPY", spd_val,
        uae4all_image_file0[0] ? "READY" : "IDLE", NULL, uae4all_image_file0[0] != '\0');

    switch_draw_preview_panel_box("FLOPPY DRIVES (DF0-DF3)");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 48.0f;
    for (int i = 0; i < 4; i++) {
        char fbuf[88];
        const char *fname = (i == 0 && g_m3u.is_active) ? g_m3u.disk_names[g_m3u.current_disk] : get_filename_only(drive_files[i]);
        switch_truncate_text(fname, 290.0f, 0.80f, fbuf, sizeof(fbuf));
        switch_draw_led(px, py, (i == 0) ? "DF0" : (i == 1 ? "DF1" : (i == 2 ? "DF2" : "DF3")),
            drive_files[i][0] != '\0', SWITCH_COLOR_AMIGA_GREEN);
        switch_draw_text(px + 68.0f, py, drive_files[i][0] ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_TEXT_DIM, 0.80f, fbuf);
        switch_draw_text_right(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W - 14.0f, py,
            mainMenu_floppyWriteProtect[i] ? SWITCH_COLOR_AMIGA_RED : SWITCH_COLOR_SUCCESS, 0.72f,
            mainMenu_floppyWriteProtect[i] ? "RO" : "RW");
        py += 30.0f;
    }
    py += 10.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.80f, "Speed: %s  |  Drive Clicks: %s", spd_val, vol_val);

    const char *sel_desc = "Manage Amiga floppy disk slots DF0-DF3";
    if (*selected_item >= 1 && *selected_item <= 4)
        sel_desc = drive_files[*selected_item - 1][0] ? drive_files[*selected_item - 1] : "Empty Drive (A: Browse, Y: Eject, ZL: Read-Only)";
    else if (*selected_item == 5) sel_desc = spd_val;
    else if (*selected_item == 6) sel_desc = "Swap disks inserted in DF0 and DF1";
    else if (*selected_item == 7) sel_desc = "Clear all 4 floppy drives";
    else if (*selected_item == 8) sel_desc = vol_val;

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Drive:", titles[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Detail:", sel_desc, SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "Write Prot:", (*selected_item >= 1 && *selected_item <= 4) ?
        (mainMenu_floppyWriteProtect[*selected_item - 1] ? "Read-Only (Press ZL to toggle)" : "Writable (Press ZL to lock)") : "Select DF0-DF3 and press ZL", SWITCH_COLOR_TEXT_MUTED);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 80.0f, "Quick Boot:", "Press X to reboot directly from DF0:", SWITCH_COLOR_AMIGA_ORANGE);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Insert / Opt", SWITCH_GLYPH_Y, "Eject", SWITCH_GLYPH_B, "Hub");
}

void switch_view_hdf_manager(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 6;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_HDF_MANAGER, input, selected_item, total_items, 3, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(s_hdf_parent_screen);
        return;
    }

    char *hdf_files[4] = { uae4all_hard_file0, uae4all_hard_file1, uae4all_hard_file2, uae4all_hard_file3 };

    if (lr_dir != 0 && *selected_item == 1) {
        s_hdf_mgr_slot = (s_hdf_mgr_slot + lr_dir + 4) % 4;
        s_hdf_mgr_analyzed = -1;
    }

    if (s_hdf_mgr_analyzed != s_hdf_mgr_slot) {
        if (hdf_files[s_hdf_mgr_slot][0] == '\0') {
            memset(&s_hdf_mgr_info, 0, sizeof(s_hdf_mgr_info));
            s_hdf_mgr_info.valid = 0;
            strcpy(s_hdf_mgr_info.error, "No HDF mounted in this slot");
        } else {
            hdf_analyze(hdf_files[s_hdf_mgr_slot], &s_hdf_mgr_info);
        }
        s_hdf_mgr_analyzed = s_hdf_mgr_slot;
    }

    if (activate) {
        int slot = s_hdf_mgr_slot;
        switch (*selected_item) {
        case 1:
            s_hdf_mgr_slot = (s_hdf_mgr_slot + 1) % 4;
            s_hdf_mgr_analyzed = -1;
            break;
        case 2:
            if (hdf_files[slot][0] == '\0')
                switch_show_message_box("HDF Manager", "Mount an HDF image in this slot first.", "OK (A)");
            else {
                uae4all_hard_file_ro[slot] = uae4all_hard_file_ro[slot] ? 0 : 1;
                reset_hdConf();
                bReloadKickstart = 1;
                gui_update();
            }
            break;
        case 3:
            if (hdf_files[slot][0] == '\0')
                switch_show_message_box("HDF Manager", "Mount an HDF image first.", "OK (A)");
            else if (switch_show_confirm_box("Backup HDF", "Create a backup copy in ./data/backups/?", "Backup", "Cancel")) {
                char err[256];
                if (hdf_backup(hdf_files[slot], "./data/backups", err, sizeof(err)) == 0)
                    switch_show_message_box("Backup Complete", "The HDF was backed up to ./data/backups/.", "OK (A)");
                else
                    switch_show_message_box("Backup Failed", err, "OK (A)");
            }
            break;
        case 4:
            if (hdf_files[slot][0] == '\0')
                switch_show_message_box("HDF Manager", "Nothing mounted in this slot.", "OK (A)");
            else if (switch_show_confirm_box("Unmount HDF", "Remove this hard-disk image from slot?", "Unmount", "Cancel")) {
                hdf_files[slot][0] = '\0';
                uae4all_hard_file_ro[slot] = 0;
                reset_hdConf();
                bReloadKickstart = 1;
                s_hdf_mgr_analyzed = -1;
                gui_update();
            }
            break;
        case 5:
            switch_gui_set_screen(SWITCH_SCREEN_HDF_CREATE);
            return;
        }
    }

    char slot_row[48];
    snprintf(slot_row, sizeof(slot_row), "Target Slot: HDF%d", s_hdf_mgr_slot + 1);
    const char *titles[6] = {
        "< Back",
        slot_row,
        "Read-Only Mode",
        "Backup HDF to ./data/backups/",
        "Unmount Slot HDF",
        "Create Blank HDF..."
    };
    const char *tags[6] = {
        "BACK",
        hdf_files[s_hdf_mgr_slot][0] ? "HDF" : "EMPTY",
        uae4all_hard_file_ro[s_hdf_mgr_slot] ? "ON" : "OFF",
        "SAVE",
        "EJECT",
        "NEW"
    };

    switch_draw_vision_frame("HDF MGR");
    int scr = s_scroll_offset[SWITCH_SCREEN_HDF_MANAGER];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, titles[i], tags[i], *selected_item == i, i == 0 || i == 5, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "HDF", tags[1], tags[2], NULL, false);

    switch_draw_preview_panel_box("HDF GEOMETRY & HEALTH");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 48.0f;
    const HdfInfo *inf = &s_hdf_mgr_info;
    if (hdf_files[s_hdf_mgr_slot][0] == '\0') {
        switch_draw_text(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.90f, "Selected slot is empty.");
        switch_draw_text(px, py + 28.0f, SWITCH_COLOR_TEXT_MUTED, 0.80f, "Select 'Create Blank HDF...' or press Left/Right on Slot.");
    } else {
        switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.85f, "File: %s", get_filename_only(hdf_files[s_hdf_mgr_slot]));
        py += 26.0f;
        switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.82f, "Size: %.2f MB (%lu bytes)", (double)inf->size / 1048576.0, inf->size);
        py += 26.0f;
        switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.80f, "Geometry: Sec %d  |  Surf %d  |  Cyl %d",
            inf->sectors_per_track, inf->surfaces, inf->cylinders);
        py += 26.0f;
        switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.80f, "FS: %s  |  Mode: %s",
            inf->filesystem, uae4all_hard_file_ro[s_hdf_mgr_slot] ? "Read-Only" : "Read/Write");
        py += 26.0f;
        switch_draw_textf(px, py, inf->valid ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_DANGER, 0.82f, "Status: %s",
            inf->valid ? (inf->is_rdb ? "RDB Multi-Partition Image" : "Valid Single-Partition HDF") : inf->error);
    }

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Action:", titles[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Image:", hdf_files[s_hdf_mgr_slot][0] ? hdf_files[s_hdf_mgr_slot] : "Empty Slot", SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "Backups:", "./data/backups/", SWITCH_COLOR_TEXT_FOLDER);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Execute", SWITCH_GLYPH_DPAD, "Change Slot", SWITCH_GLYPH_B, "Back");
}

void switch_view_hdf_create(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 1 + HDF_CREATE_SIZE_COUNT;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_HDF_CREATE, input, selected_item, total_items, 4, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(s_hdf_parent_screen);
        return;
    }

    if (activate && *selected_item >= 1 && *selected_item <= HDF_CREATE_SIZE_COUNT) {
        int saved_slot = s_hdf_mgr_slot;
        s_hdf_mgr_slot = *selected_item - 1;
        hdf_create_blank_into_slot((saved_slot >= 0 && saved_slot < 4) ? saved_slot : 0);
        s_hdf_mgr_slot = (saved_slot >= 0 && saved_slot < 4) ? saved_slot : 0;
        switch_gui_set_screen(SWITCH_SCREEN_HARD_DISK);
        return;
    }

    char labels[1 + HDF_CREATE_SIZE_COUNT][48];
    strcpy(labels[0], "< Back");
    for (int i = 0; i < HDF_CREATE_SIZE_COUNT; i++)
        snprintf(labels[1 + i], sizeof(labels[1 + i]), "Create Blank %d MB HDF", s_hdf_create_sizes[i]);

    switch_draw_vision_frame("NEW HDF");
    int scr = s_scroll_offset[SWITCH_SCREEN_HDF_CREATE];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, labels[i], i == 0 ? "BACK" : "NEW", *selected_item == i, i == 0, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "CREATE", "HDF", "TARGET", NULL, false);

    switch_draw_preview_panel_box("CREATE BLANK HARDFILE IMAGE");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 52.0f;
    switch_draw_text(px, py, SWITCH_COLOR_TEXT_WHITE, 0.90f, "Creates an unformatted Amiga hard disk image (.hdf)");
    switch_draw_text(px, py + 28.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.82f, "and mounts it automatically in Hard Disk Slot HDF1.");
    switch_draw_text(px, py + 62.0f, SWITCH_COLOR_TEXT_MUTED, 0.80f, "Destination: ./data/blank_<size>MB.hdf");
    switch_draw_text(px, py + 90.0f, SWITCH_COLOR_AMIGA_ORANGE, 0.80f, "After mounting, boot Workbench to Quick Format the partition.");

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Selection:", labels[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Target Slot:", "HDF1 (Mounts automatically)", SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Create HDF", SWITCH_GLYPH_B, "Back", SWITCH_GLYPH_PLUS, "Boot Amiga");
}

void switch_view_hard_disk(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 9;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_HARD_DISK, input, selected_item, total_items, 4, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_ADVANCED);
        return;
    }

    char *hdf_files[4] = { uae4all_hard_file0, uae4all_hard_file1, uae4all_hard_file2, uae4all_hard_file3 };

    if (lr_dir != 0 && *selected_item == 5) {
        mainMenu_bootHD = (mainMenu_bootHD + lr_dir + 3) % 3;
        reset_hdConf();
        bReloadKickstart = 1;
    }

    if (activate) {
        if (*selected_item >= 1 && *selected_item <= 4) {
            int idx = *selected_item - 1;
            char new_file[512];
            new_file[0] = '\0';
            int res = switch_gui_run_browser(new_file, currentDir[0] ? currentDir : "./roms", 4 + idx);
            if (res == 1) {
                cdrom_close_image();
                cdrom_set_cd32_mode(0);
                copy_drive_path(hdf_files[idx], new_file);
                make_hard_file_cfg_line(hdf_files[idx]);
                mainMenu_whdload_game[0] = '\0';
                uae4all_hard_dir[0] = '\0';
                mainMenu_bootHD = 2;
                reset_hdConf();
                ApplyAutomaticGamePreset(1);
                switch_select_kickstart_with_fallback(kickstart);
                bReloadKickstart = 1;
                s_hdf_mgr_analyzed = -1;
                gui_update();
            } else if (res == 2) {
                hdf_files[idx][0] = '\0';
                reset_hdConf();
                bReloadKickstart = 1;
                s_hdf_mgr_analyzed = -1;
                gui_update();
            }
        } else if (*selected_item == 5) {
            mainMenu_bootHD = (mainMenu_bootHD + 1) % 3;
            reset_hdConf();
            bReloadKickstart = 1;
        } else if (*selected_item == 6) {
            s_hdf_parent_screen = SWITCH_SCREEN_HARD_DISK;
            switch_gui_set_screen(SWITCH_SCREEN_HDF_MANAGER);
            return;
        } else if (*selected_item == 7) {
            s_hdf_parent_screen = SWITCH_SCREEN_HARD_DISK;
            switch_gui_set_screen(SWITCH_SCREEN_HDF_CREATE);
            return;
        } else if (*selected_item == 8) {
            for (int i = 0; i < 4; i++) hdf_files[i][0] = '\0';
            mainMenu_bootHD = 0;
            reset_hdConf();
            bReloadKickstart = 1;
            s_hdf_mgr_analyzed = -1;
            gui_update();
        }
    }

    if ((input->pressed & SWITCH_BTN_Y) && *selected_item >= 1 && *selected_item <= 4) {
        int idx = *selected_item - 1;
        hdf_files[idx][0] = '\0';
        reset_hdConf();
        bReloadKickstart = 1;
        s_hdf_mgr_analyzed = -1;
        gui_update();
    }

    if ((input->pressed & SWITCH_BTN_X) && *selected_item >= 1 && *selected_item <= 4) {
        s_hdf_mgr_slot = *selected_item - 1;
        s_hdf_mgr_analyzed = -1;
        s_hdf_parent_screen = SWITCH_SCREEN_HARD_DISK;
        switch_gui_set_screen(SWITCH_SCREEN_HDF_MANAGER);
        return;
    }

    const char *boot_names[3] = { "Off", "HD Directory", "HDF Files" };
    char r_hdf[4][80];
    for (int i = 0; i < 4; i++)
        snprintf(r_hdf[i], sizeof(r_hdf[i]), "HDF%d: %s", i + 1, get_filename_only(hdf_files[i]));

    const char *titles[9] = {
        "< Back to Hub",
        r_hdf[0], r_hdf[1], r_hdf[2], r_hdf[3],
        "Boot Hard Drive Mode",
        "HDF Inspector & Backup...",
        "Create Blank HDF...",
        "Eject All HDF Images"
    };
    const char *tags[9] = {
        "BACK",
        hdf_files[0][0] ? "HDF" : "EMPTY",
        hdf_files[1][0] ? "HDF" : "EMPTY",
        hdf_files[2][0] ? "HDF" : "EMPTY",
        hdf_files[3][0] ? "HDF" : "EMPTY",
        boot_names[mainMenu_bootHD % 3],
        "MGR",
        "NEW",
        "EJECT"
    };

    switch_draw_vision_frame("HARD DISK");
    int scr = s_scroll_offset[SWITCH_SCREEN_HARD_DISK];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, titles[i], tags[i], *selected_item == i, i == 0 || i == 6 || i == 7, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "HDF", boot_names[mainMenu_bootHD % 3],
        uae4all_hard_file0[0] ? "MOUNT" : "IDLE", NULL, uae4all_hard_file0[0] != '\0');

    switch_draw_preview_panel_box("HARD DISK SLOTS (HDF1-HDF4)");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 48.0f;
    for (int i = 0; i < 4; i++) {
        char fbuf[88];
        switch_truncate_text(get_filename_only(hdf_files[i]), 290.0f, 0.80f, fbuf, sizeof(fbuf));
        switch_draw_led(px, py, i == 0 ? "HDF1" : (i == 1 ? "HDF2" : (i == 2 ? "HDF3" : "HDF4")),
            hdf_files[i][0] != '\0', SWITCH_COLOR_AMIGA_ORANGE);
        switch_draw_text(px + 74.0f, py, hdf_files[i][0] ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_TEXT_DIM, 0.80f, fbuf);
        switch_draw_text_right(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W - 14.0f, py,
            uae4all_hard_file_ro[i] ? SWITCH_COLOR_AMIGA_RED : SWITCH_COLOR_SUCCESS, 0.72f,
            uae4all_hard_file_ro[i] ? "RO" : "RW");
        py += 30.0f;
    }
    py += 10.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.80f, "Boot HD: %s  |  Dir: %s",
        boot_names[mainMenu_bootHD % 3], uae4all_hard_dir[0] ? uae4all_hard_dir : "None");

    const char *path_str = (*selected_item >= 1 && *selected_item <= 4 && hdf_files[*selected_item - 1][0]) ?
        hdf_files[*selected_item - 1] : "Press A to browse .hdf, Y to eject, X to inspect geometry";
    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Slot:", titles[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Path:", path_str, SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "Boot Mode:", boot_names[mainMenu_bootHD % 3], SWITCH_COLOR_TEXT_MUTED);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Select", SWITCH_GLYPH_X, "HDF Mgr", SWITCH_GLYPH_B, "Hub");
}

static float s_whdload_cover_angle = 0.0f;

static void whdload_cover_unload(void)
{
    cover_mgr_unload();
}

static void whdload_cover_load(const char *game_name)
{
    if (!game_name || game_name[0] == '\0') {
        cover_mgr_unload();
        return;
    }
    cover_mgr_load(game_name, NULL);
}


static void whdload_install_flow(int *selected_item);

#define WHDLOAD_FAVORITES_FILE "./data/favorites.txt"
#define WHDLOAD_RECENT_FILE    "./data/recent.txt"
#define MAX_WHDLOAD_GAMES      4096

static int s_whdload_filter = 0;
static char s_whdload_last_game[128] = "";
static bool s_whd_games_loaded = false;

static char s_favs[MAX_WHDLOAD_GAMES][128];
static int s_fav_count = 0;
static char s_recents[20][128];
static int s_recent_count = 0;
static bool s_whdload_meta_loaded = false;

static void whdload_read_name_list(const char *path, char names[][128], int max_names, int *count)
{
    *count = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    char line[160];
    while (*count < max_names && fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') continue;
        strncpy(names[*count], line, 127);
        names[*count][127] = '\0';
        (*count)++;
    }
    fclose(f);
}

static void whdload_refresh_meta(void)
{
    if (s_whdload_meta_loaded) return;
    whdload_read_name_list(WHDLOAD_FAVORITES_FILE, s_favs, MAX_WHDLOAD_GAMES, &s_fav_count);
    whdload_read_name_list(WHDLOAD_RECENT_FILE, s_recents, 20, &s_recent_count);
    s_whdload_meta_loaded = true;
}

static bool whdload_is_favorite(const char *game)
{
    for (int i = 0; i < s_fav_count; i++) {
        if (strcmp(s_favs[i], game) == 0) return true;
    }
    return false;
}

static bool whdload_is_recent(const char *game)
{
    for (int i = 0; i < s_recent_count; i++) {
        if (strcmp(s_recents[i], game) == 0) return true;
    }
    return false;
}

static void whdload_toggle_favorite(const char *game)
{
    static char lines[MAX_WHDLOAD_GAMES][128];
    int count = 0;
    bool was_favorite = false;
    FILE *f = fopen(WHDLOAD_FAVORITES_FILE, "rb");
    if (f) {
        char line[160];
        while (count < MAX_WHDLOAD_GAMES && fgets(line, sizeof(line), f)) {
            line[strcspn(line, "\r\n")] = '\0';
            if (line[0] == '\0') continue;
            if (strcmp(line, game) == 0) {
                was_favorite = true;
                continue;
            }
            strncpy(lines[count], line, 127);
            lines[count][127] = '\0';
            count++;
        }
        fclose(f);
    }
    if (!was_favorite && count < MAX_WHDLOAD_GAMES) {
        strncpy(lines[count], game, 127);
        lines[count][127] = '\0';
        count++;
    }
    f = fopen(WHDLOAD_FAVORITES_FILE, "wb");
    if (f) {
        for (int i = 0; i < count; i++)
            fprintf(f, "%s\n", lines[i]);
        fclose(f);
        s_whdload_meta_loaded = false;
        whdload_refresh_meta();
    }
}

static void whdload_mark_recent(const char *game)
{
    char lines[20][128];
    int count = 0;
    FILE *f = fopen(WHDLOAD_RECENT_FILE, "rb");
    if (f) {
        char line[160];
        while (count < 20 && fgets(line, sizeof(line), f)) {
            line[strcspn(line, "\r\n")] = '\0';
            if (line[0] && strcmp(line, game) != 0) {
                strncpy(lines[count], line, 127);
                lines[count][127] = '\0';
                count++;
            }
        }
        fclose(f);
    }
    f = fopen(WHDLOAD_RECENT_FILE, "wb");
    if (f) {
        fprintf(f, "%s\n", game);
        for (int i = 0; i < count; i++)
            fprintf(f, "%s\n", lines[i]);
        fclose(f);
        s_whdload_meta_loaded = false;
        whdload_refresh_meta();
    }
}

static int vita_has_inserted_floppy(void)
{
    return uae4all_image_file0[0] != '\0' || uae4all_image_file1[0] != '\0' ||
           uae4all_image_file2[0] != '\0' || uae4all_image_file3[0] != '\0';
}

static int vita_has_mounted_hdf(void)
{
    return uae4all_hard_file0[0] != '\0' || uae4all_hard_file1[0] != '\0' ||
           uae4all_hard_file2[0] != '\0' || uae4all_hard_file3[0] != '\0';
}

static void vita_eject_all_floppies(void)
{
    uae4all_image_file0[0] = '\0';
    uae4all_image_file1[0] = '\0';
    uae4all_image_file2[0] = '\0';
    uae4all_image_file3[0] = '\0';
    gui_update();
}

static void vita_eject_all_hdf(void)
{
    uae4all_hard_file0[0] = '\0';
    uae4all_hard_file1[0] = '\0';
    uae4all_hard_file2[0] = '\0';
    uae4all_hard_file3[0] = '\0';
    uae4all_hard_file_ro[0] = 0;
    uae4all_hard_file_ro[1] = 0;
    uae4all_hard_file_ro[2] = 0;
    uae4all_hard_file_ro[3] = 0;
    reset_hdConf();
    gui_update();
}

static void switch_unmount_cd32(void)
{
    cdrom_close_image();
    cdrom_set_cd32_mode(0);
}

static void switch_reset_media_state(void)
{
    switch_unmount_cd32();
    vita_eject_all_floppies();
    vita_eject_all_hdf();
    m3u_clear();
    mainMenu_whdload_game[0] = '\0';
    uae4all_hard_dir[0] = '\0';
    mainMenu_bootHD = 0;
    reset_hdConf();
}

int switch_confirm_eject_for_hard_disk_launch(void)
{
    if (!vita_has_inserted_floppy())
        return 1;
    if (!switch_show_confirm_box("Floppy Disk Detected",
            "A floppy disk is inserted. Eject it before launching this hard-disk game?",
            "Eject and Launch (A)", "Cancel Launch (B)"))
        return 0;
    vita_eject_all_floppies();
    return 1;
}

static int vita_confirm_eject_for_whdload_launch(void)
{
    int has_floppy = vita_has_inserted_floppy();
    int has_hdf = vita_has_mounted_hdf();
    if (!has_floppy && !has_hdf)
        return 1;
    const char *message;
    if (has_floppy && has_hdf)
        message = "A floppy disk and an HDF image are mounted. Eject them before launching this WHDLoad game?";
    else if (has_hdf)
        message = "An HDF image is mounted. Eject it before launching this WHDLoad game?";
    else
        message = "A floppy disk is inserted. Eject it before launching this WHDLoad game?";
    if (!switch_show_confirm_box("Media Detected", message,
            "Eject and Launch (A)", "Cancel Launch (B)"))
        return 0;
    if (has_floppy)
        vita_eject_all_floppies();
    if (has_hdf)
        vita_eject_all_hdf();
    return 1;
}

static void whdload_ensure_game_dir(const char *game)
{
    mkdir(SAVE_PREFIX, 0777);
    char dir[256];
    snprintf(dir, sizeof(dir), "%s%s", SAVE_PREFIX, game);
    mkdir(dir, 0777);
}

static char whdload_get_entry_letter(const char *name)
{
    if (!name || name[0] == '\0') return ' ';
    int idx = 0;
    while (name[idx] != '\0' && (name[idx] == '[' || name[idx] == '(' || name[idx] == '_' || name[idx] == '.' || name[idx] == ' ' || name[idx] == '-')) {
        idx++;
    }
    if (name[idx] == '\0') return (char)toupper((unsigned char)name[0]);
    return (char)toupper((unsigned char)name[idx]);
}

static int whdload_find_next_letter_index(char games[][128], const int *vis_index, int vis_count, int cur_vis_idx, int direction)
{
    if (vis_count <= 1) return 0;
    if (cur_vis_idx < 0) cur_vis_idx = 0;
    if (cur_vis_idx >= vis_count) cur_vis_idx = vis_count - 1;
    char cur_char = whdload_get_entry_letter(games[vis_index[cur_vis_idx]]);

    if (direction > 0) {
        for (int i = cur_vis_idx + 1; i < vis_count; i++) {
            char c = whdload_get_entry_letter(games[vis_index[i]]);
            if (c != cur_char) {
                return i;
            }
        }
        return 0;
    } else {
        for (int i = cur_vis_idx - 1; i >= 0; i--) {
            char c = whdload_get_entry_letter(games[vis_index[i]]);
            if (c != cur_char) {
                while (i > 0 && whdload_get_entry_letter(games[vis_index[i - 1]]) == c) {
                    i--;
                }
                return i;
            }
        }
        return vis_count - 1;
    }
}

static void whdload_install_flow(int *selected_item)
{
    char archive_path[512];
    char installed_path[512];
    archive_path[0] = '\0';
    installed_path[0] = '\0';
    int result = switch_gui_run_browser(archive_path, currentDir, 11);
    if (result == 1) {
        if (switch_whdload_install_lha(archive_path, installed_path, sizeof(installed_path))) {
            const char *folder = strrchr(installed_path, '/');
            folder = folder ? folder + 1 : installed_path;
            if (folder && folder[0]) {
                whdload_ensure_game_dir(folder);
                strncpy(s_whdload_last_game, folder, sizeof(s_whdload_last_game) - 1);
                s_whdload_last_game[sizeof(s_whdload_last_game) - 1] = '\0';
                whdload_cover_load(folder);
                s_whdload_filter = 0;
                switch_library_mark_dirty();

                if (selected_item) {
                    static char games[MAX_WHDLOAD_GAMES][128];
                    int game_count = switch_whdload_list(games, MAX_WHDLOAD_GAMES);
                    for (int i = 0; i < game_count; i++) {
                        if (strcmp(games[i], folder) == 0) {
                            *selected_item = 5 + i;
                            break;
                        }
                    }
                }

                if (switch_whdload_can_launch(folder)) {
                    char msg[384];
                    snprintf(msg, sizeof(msg), "\"%s\" has been installed successfully.\n\nDo you want to launch the game now or return to the WHDLoad menu?", folder);
                    if (switch_show_confirm_box("Installation Complete", msg, "Launch Game", "WHDLoad Menu")) {
                        if (vita_confirm_eject_for_whdload_launch()) {
                            filesys_prepare_reset();
                            filesys_reset();

                            strncpy(mainMenu_whdload_game, folder, sizeof(mainMenu_whdload_game) - 1);
                            mainMenu_whdload_game[sizeof(mainMenu_whdload_game) - 1] = '\0';
                            whdload_mark_recent(folder);

                            strncpy(uae4all_hard_dir, switch_whdload_game_root(mainMenu_whdload_game), 255);
                            uae4all_hard_dir[255] = '\0';
                            ApplyWHDLoadPreset(folder);
                            switch_set_kickstart(kickstart, 0);

                            switch_whdload_prepare_launch(folder);

                            gui_update();
                            mainMenu_case = MAIN_MENU_CASE_RESET;
                            return;
                        }
                    }
                    return;
                }
            }
            s_whd_games_loaded = false;
            switch_show_message_box("Installation Complete", "The LHA archive was extracted to the WHDLoad library.", "OK (A)");
        } else {
            char err_buf[300];
            snprintf(err_buf, sizeof(err_buf), "The LHA archive could not be extracted.\n%s", switch_whdload_get_last_error());
            switch_show_message_box("Installation Failed", err_buf, "OK (A)");
        }
    }
}

void switch_view_whdload(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    static char games[MAX_WHDLOAD_GAMES][128];
    static int s_whd_game_count = 0;
    if (!s_whd_games_loaded) {
        s_whd_game_count = switch_whdload_list(games, MAX_WHDLOAD_GAMES);
        s_whd_games_loaded = true;
    }
    int game_count = s_whd_game_count;
    whdload_refresh_meta();

    static int vis_index[MAX_WHDLOAD_GAMES];
    int vis_count = 0;
    for (int k = 0; k < game_count; k++) {
        bool keep = (s_whdload_filter == 1) ? whdload_is_favorite(games[k])
                  : ((s_whdload_filter == 2) ? whdload_is_recent(games[k]) : true);
        if (keep)
            vis_index[vis_count++] = k;
    }

    const int head_rows = 8;
    const int total_items = head_rows + vis_count;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_WHDLOAD, input, selected_item, total_items, 8, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(s_whd_parent_screen);
        return;
    }

    if (vis_count > 0 && (*selected_item >= head_rows)) {
        if (lr_dir != 0 || (input->pressed & (SWITCH_BTN_L | SWITCH_BTN_R))) {
            int dir = (lr_dir != 0) ? lr_dir : ((input->pressed & SWITCH_BTN_R) ? 1 : -1);
            int cur_vis = *selected_item - head_rows;
            int next_vis = whdload_find_next_letter_index(games, vis_index, vis_count, cur_vis, dir);
            *selected_item = head_rows + next_vis;
            switch_sync_list_scroll(SWITCH_SCREEN_WHDLOAD, *selected_item, total_items);
        }
    } else if (lr_dir != 0) {
        if (*selected_item == 4)
            mainMenu_whdload_mode = (mainMenu_whdload_mode + 1) % 2;
        else if (*selected_item == 5)
            mainMenu_whdload_blitter = (mainMenu_whdload_blitter + (lr_dir > 0 ? 1 : 3)) % 4;
        else if (*selected_item == 7)
            s_whdload_filter = (s_whdload_filter + lr_dir + 3) % 3;
    }

    static int s_last_whd_sel = -1;
    if (*selected_item >= head_rows) {
        if (*selected_item != s_last_whd_sel) {
            s_last_whd_sel = *selected_item;
            const char *game = games[vis_index[*selected_item - head_rows]];
            strncpy(s_whdload_last_game, game, sizeof(s_whdload_last_game) - 1);
            s_whdload_last_game[sizeof(s_whdload_last_game) - 1] = '\0';
            whdload_cover_load(game);
        }
    } else if (s_last_whd_sel != -1) {
        s_last_whd_sel = -1;
        whdload_cover_unload();
    }

    if (activate) {
        if (*selected_item == 1) {
            if (s_whdload_last_game[0] == '\0') {
                switch_show_message_box("Download Cover", "Select a game first, then choose Download Cover Art.", "OK (A)");
            } else {
                char out_path[512];
                out_path[0] = '\0';
                int rc = vita_cover_download(s_whdload_last_game, out_path, sizeof(out_path));
                if (rc == 0) {
                    whdload_cover_load(s_whdload_last_game);
                    switch_show_message_box("Cover Downloaded", "Boxart saved to:\n./data/covers/", "OK (A)");
                } else if (rc == -6) {
                    switch_show_message_box("Cover Not Found", "No boxart for this game on the cover server.", "OK (A)");
                } else {
                    switch_show_message_box("Download Failed", "Network error or server URL not configured.\n./data/covers/source.txt", "OK (A)");
                }
            }
        } else if (*selected_item == 2) {
            whdload_install_flow(selected_item);
            return;
        } else if (*selected_item == 3) {
            char *args = kbdswitch_get_str((char*)"WHDLoad Arguments:", mainMenu_whdload_args, 200, 0);
            if (args) {
                strncpy(mainMenu_whdload_args, args, sizeof(mainMenu_whdload_args) - 1);
                mainMenu_whdload_args[sizeof(mainMenu_whdload_args) - 1] = '\0';
                switch_show_message_box("WHDLoad Arguments", mainMenu_whdload_args[0] ? mainMenu_whdload_args : "Arguments cleared (Default).", "OK (A)");
            }
        } else if (*selected_item == 4) {
            mainMenu_whdload_mode = (mainMenu_whdload_mode + 1) % 2;
        } else if (*selected_item == 5) {
            mainMenu_whdload_blitter = (mainMenu_whdload_blitter + 1) % 4;
        } else if (*selected_item == 6) {
            const char *pick = s_whdload_last_game[0] ? s_whdload_last_game : mainMenu_whdload_game;
            strncpy(uae4all_hard_dir, switch_whdload_game_root(pick), 255);
            uae4all_hard_dir[255] = '\0';
            mainMenu_bootHD = 1;
            reset_hdConf();
            gui_update();
            mainMenu_whdload_game[0] = '\0';
            switch_show_message_box("WHDLoad Directory", "WHDLoad folder selected as HD directory (Workbench required).", "OK (A)");
        } else if (*selected_item == 7) {
            s_whdload_filter = (s_whdload_filter + 1) % 3;
            s_last_whd_sel = -1;
        } else if (*selected_item >= head_rows) {
            const char *game_name = games[vis_index[*selected_item - head_rows]];
            if (switch_whdload_can_launch(game_name)) {
                if (!vita_confirm_eject_for_whdload_launch())
                    return;
                filesys_prepare_reset();
                filesys_reset();
                strncpy(mainMenu_whdload_game, game_name, sizeof(mainMenu_whdload_game) - 1);
                mainMenu_whdload_game[sizeof(mainMenu_whdload_game) - 1] = '\0';
                whdload_ensure_game_dir(game_name);
                whdload_mark_recent(game_name);
                strncpy(uae4all_hard_dir, switch_whdload_game_root(mainMenu_whdload_game), 255);
                uae4all_hard_dir[255] = '\0';
                ApplyWHDLoadPreset(game_name);
                switch_set_kickstart(kickstart, 0);
                switch_whdload_prepare_launch(game_name);
                gui_update();
                mainMenu_case = MAIN_MENU_CASE_RESET;
                return;
            } else {
                switch_show_message_box("WHDLoad Error", "No .slave file was found in the game directory.", "OK (A)");
            }
        }
    }

    if (input->pressed & SWITCH_BTN_Y) {
        whdload_install_flow(selected_item);
        return;
    }
    if (input->pressed & SWITCH_BTN_X) {
        s_whdload_filter = (s_whdload_filter + 1) % 3;
        s_last_whd_sel = -1;
    }
    if ((input->pressed & SWITCH_BTN_ZL) && *selected_item >= head_rows) {
        whdload_toggle_favorite(games[vis_index[*selected_item - head_rows]]);
    }

    const char *hw_modes[2] = { "AUTO", "A1200" };
    const char *blit_modes[4] = { "AUTO", "NORM", "IMM", "IMP" };
    const char *filt_modes[3] = { "ALL", "FAV", "REC" };

    const char *head_titles[8] = {
        "< Back to Hub",
        "Download Cover Art",
        "Install Game from .LHA...",
        "WHDLoad Arguments",
        "WHDLoad Hardware Mode",
        "WHDLoad Blitter Mode",
        "Use WHDLoad Root as HD Dir",
        "Library Filter"
    };
    const char *head_tags[8] = {
        "BACK",
        "WEB",
        "LHA",
        mainMenu_whdload_args[0] ? "ARGS" : "DEF",
        hw_modes[mainMenu_whdload_mode % 2],
        blit_modes[mainMenu_whdload_blitter % 4],
        "HDD",
        filt_modes[s_whdload_filter % 3]
    };

    switch_draw_vision_frame("WHDLOAD");
    int scr = s_scroll_offset[SWITCH_SCREEN_WHDLOAD];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        if (i < head_rows) {
            switch_draw_vision_row(slot, head_titles[i], head_tags[i], *selected_item == i, i == 0 || i == 2, false);
        } else {
            int orig = vis_index[i - head_rows];
            bool fav = whdload_is_favorite(games[orig]);
            switch_draw_vision_row(slot, games[orig], "WHD", *selected_item == i, false, fav);
        }
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);

    char mid_b[24];
    snprintf(mid_b, sizeof(mid_b), "%d", vis_count);
    switch_draw_vision_side_panel(sysinfo, "WHDLOAD", mid_b, filt_modes[s_whdload_filter % 3],
        hw_modes[mainMenu_whdload_mode % 2], *selected_item >= head_rows);

    bool is_game = (*selected_item >= head_rows);
    const char *preview_title = is_game ? games[vis_index[*selected_item - head_rows]] : head_titles[*selected_item];

    switch_draw_preview_panel_box(NULL);
    SDL_Surface *wh_cover = is_game ? cover_mgr_get() : NULL;
    if (wh_cover) {
        float sx = (SWITCH_PREVIEW_W - 16.0f) / (float)wh_cover->w;
        float sy = (SWITCH_PREVIEW_H - 16.0f) / (float)wh_cover->h;
        float sc = (sx < sy) ? sx : sy;
        if (sc > 2.0f) sc = 2.0f;
        int dw = (int)((float)wh_cover->w * sc);
        int dh = (int)((float)wh_cover->h * sc);
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        SDL_Rect dst_r = {
            (Sint16)(SWITCH_PREVIEW_X + (SWITCH_PREVIEW_W - (float)dw) * 0.5f),
            (Sint16)(SWITCH_PREVIEW_Y + (SWITCH_PREVIEW_H - (float)dh) * 0.5f),
            (Uint16)dw, (Uint16)dh
        };
        SDL_SoftStretch(wh_cover, NULL, prSDLScreen, &dst_r);
    } else {
        s_whdload_cover_angle += 0.08f;
        switch_draw_boing_ball_icon(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 96.0f, 36.0f, s_whdload_cover_angle);
        switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 156.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.96f,
            is_game ? "NO COVER FOUND" : "WHDLOAD PACKAGE MANAGER");
        switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 186.0f, SWITCH_COLOR_TEXT_MUTED, 0.78f,
            is_game ? "Select 'Download Cover Art' or capture in Quick Menu" : "Press Y to install a new .LHA archive");
    }

    if (is_game) {
        char mk[256];
        cover_mgr_normalize(preview_title, mk, sizeof(mk));
        struct GameMetadata gm;
        bool has_meta = meta_db_lookup(mk, &gm);
        int is_aga = 1;
        const char *hw_s = is_aga ? "A1200 AGA | 68020 | KS 3.1 | 4MB Fast" : "A500 OCS | 68000 | KS 1.3 | 4MB Fast";
        char yr[128], dev[128];
        if (has_meta && strcmp(gm.year, "N/A") != 0)
            snprintf(yr, sizeof(yr), "%s  |  %s", gm.year, gm.genre);
        else
            snprintf(yr, sizeof(yr), "WHDLoad Slave Package");
        if (has_meta && strcmp(gm.developer, "N/A") != 0)
            snprintf(dev, sizeof(dev), "%s  (Players: %s)", gm.developer, gm.players);
        else
            snprintf(dev, sizeof(dev), "Installed in ./whdload/");

        switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Game:", preview_title, SWITCH_COLOR_TEXT_WHITE);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Released:", yr, SWITCH_COLOR_AMIGA_ORANGE);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "Developer:", dev, SWITCH_COLOR_TEXT_MUTED);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 80.0f, "Hardware:", hw_s, SWITCH_COLOR_CYAN_BRIGHT);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 104.0f,"Keys:", "ZL: Fav  |  X: Filter  |  L/R: Jump A-Z", SWITCH_COLOR_TEXT_DIM);
    } else {
        switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Option:", preview_title, SWITCH_COLOR_TEXT_WHITE);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Library:", vis_count > 0 ? "WHDLoad folder scanned" : "Empty - use Y to install .LHA archive", SWITCH_COLOR_CYAN_BRIGHT);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "Arguments:", mainMenu_whdload_args[0] ? mainMenu_whdload_args : "Default Slave Options", SWITCH_COLOR_TEXT_MUTED);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 80.0f, "Keys:", "X: Cycle Filter  |  Y: Install LHA Archive", SWITCH_COLOR_TEXT_DIM);
    }
    switch_draw_info_hints_3(SWITCH_GLYPH_A, is_game ? "Launch" : "Select", SWITCH_GLYPH_Y, "Install LHA", SWITCH_GLYPH_B, "Hub");
}

enum SwitchLibGameType {
    SWITCH_LIB_WHDLOAD = 0,
    SWITCH_LIB_FLOPPY,
    SWITCH_LIB_M3U,
    SWITCH_LIB_LHA,
    SWITCH_LIB_ZIP,
    SWITCH_LIB_CD32,
    SWITCH_LIB_HDF
};

struct SwitchLibGame {
    char title[128];
    char path[512];
    SwitchLibGameType type;
    int model;
};

static bool str_contains_token(const char *str, const char *tok)
{
    if (!str || !tok || !*tok) return false;
    size_t tok_len = strlen(tok);
    const char *p = str;
    while (*p) {
        if (strncasecmp(p, tok, tok_len) == 0) {
            bool pre_ok = (p == str || !isalnum((unsigned char)*(p - 1)));
            bool post_ok = (*(p + tok_len) == '\0' || !isalnum((unsigned char)*(p + tok_len)));
            if (pre_ok && post_ok) return true;
        }
        p++;
    }
    return false;
}

static int switch_detect_floppy_profile(const char *path, const char *title)
{
    if (str_contains_token(title, "AGA") || str_contains_token(path, "AGA") ||
        str_contains_token(title, "A1200") || str_contains_token(path, "A1200") ||
        str_contains_token(title, "A4000") || str_contains_token(path, "A4000") ||
        str_contains_token(title, "68020") || str_contains_token(path, "68020")) {
        return 2;
    }

    if (str_contains_token(title, "ECS") || str_contains_token(path, "ECS") ||
        str_contains_token(title, "A600") || str_contains_token(path, "A600") ||
        str_contains_token(title, "Kick20") || str_contains_token(path, "Kick20") ||
        str_contains_token(title, "2.04") || str_contains_token(path, "2.04") ||
        str_contains_token(title, "2.05") || str_contains_token(path, "2.05")) {
        return 1;
    }

    if (path) {
        const char *dot = strrchr(path, '.');
        if (dot && strcasecmp(dot, ".adf") == 0) {
            FILE *f = fopen(path, "rb");
            if (f) {
                char buf[1024];
                size_t n = fread(buf, 1, sizeof(buf), f);
                fclose(f);
                if (n >= 64) {
                    for (size_t i = 0; i + 3 <= n; i++) {
                        if (memcmp(buf + i, "AGA", 3) == 0 ||
                            memcmp(buf + i, "aga", 3) == 0) {
                            return 2;
                        }
                        if (i + 5 <= n && (memcmp(buf + i, "A1200", 5) == 0 ||
                                           memcmp(buf + i, "68020", 5) == 0)) {
                            return 2;
                        }
                        if (i + 4 <= n && (memcmp(buf + i, "A600", 4) == 0 ||
                                           memcmp(buf + i, "a600", 4) == 0)) {
                            return 1;
                        }
                    }
                }
            }
        }
    }

    return 0;
}

static void switch_apply_floppy_model(int model)
{
    mainMenu_rtgMemory = 0;
    if (model == 2) {
        kickstart = 3;
        if (!switch_set_kickstart(kickstart, 0)) {
            kickstart = 1;
            switch_set_kickstart(kickstart, 0);
        }
        extfile[0] = '\0';
        mainMenu_CPU_model = 1;
        mainMenu_chipset = 2;
        mainMenu_chipMemory = 2;
        mainMenu_slowMemory = 0;
        mainMenu_fastMemory = 3;
        UpdateCPUModelSettings();
        UpdateMemorySettings();
        UpdateChipsetSettings();
        bReloadKickstart = 1;
    } else if (model == 1) {
        kickstart = 11;
        if (!switch_set_kickstart(kickstart, 0)) {
            kickstart = 2;
            if (!switch_set_kickstart(kickstart, 0)) {
                kickstart = 3;
                if (!switch_set_kickstart(kickstart, 0)) {
                    kickstart = 1;
                    switch_set_kickstart(kickstart, 0);
                }
            }
        }
        extfile[0] = '\0';
        mainMenu_CPU_model = 0;
        mainMenu_chipset = 1;
        mainMenu_chipMemory = 1;
        mainMenu_slowMemory = 0;
        mainMenu_fastMemory = 1;
        UpdateCPUModelSettings();
        UpdateMemorySettings();
        UpdateChipsetSettings();
        bReloadKickstart = 1;
    } else {
        kickstart = 1;
        if (!switch_set_kickstart(kickstart, 0)) {
            kickstart = 3;
            switch_set_kickstart(kickstart, 0);
        }
        extfile[0] = '\0';
        mainMenu_CPU_model = 0;
        mainMenu_chipset = 0;
        mainMenu_chipMemory = 0;
        mainMenu_slowMemory = 1;
        mainMenu_fastMemory = 0;
        UpdateCPUModelSettings();
        UpdateMemorySettings();
        UpdateChipsetSettings();
        bReloadKickstart = 1;
    }
}

static SwitchLibGame s_lib_games[4096];
static int s_lib_game_count = 0;
static bool s_lib_scanned = false;
static int s_lib_filter = 0;
static char s_lib_search[64] = "";

static bool lib_title_matches(const char *title, const char *query)
{
    if (!query || query[0] == '\0')
        return true;
    if (!title)
        return false;
    size_t qlen = strlen(query);
    for (const char *p = title; *p; p++) {
        if (strncasecmp(p, query, qlen) == 0)
            return true;
    }
    return false;
}

struct SwitchLibCacheEntry {
    char path[512];
    char title[128];
    int32_t type;
    int32_t model;
    int64_t mtime;
    int64_t size;
};

static SwitchLibCacheEntry s_lib_cache[4096];
static int s_lib_cache_count = 0;
static bool s_lib_cache_modified = false;
static volatile int s_lib_refresh_requested = 0;

static void get_cache_path(char *out, size_t sz)
{
    if (launchDir[0] != '\0' && strcmp(launchDir, ".") != 0) {
        snprintf(out, sz, "%s/conf/game_library.cache", launchDir);
    } else {
        snprintf(out, sz, "./conf/game_library.cache");
    }
}

static void lib_cache_load(void)
{
    s_lib_cache_count = 0;
    s_lib_cache_modified = false;
    char cpath[512];
    get_cache_path(cpath, sizeof(cpath));
    FILE *f = fopen(cpath, "rb");
    if (!f) {
        f = fopen("./conf/game_library.cache", "rb");
    }
    if (!f) return;
    char magic[4];
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "U4LC", 4) != 0) {
        fclose(f);
        return;
    }
    uint32_t ver = 0;
    if (fread(&ver, sizeof(ver), 1, f) != 1 || ver != 1) {
        fclose(f);
        return;
    }
    uint32_t cnt = 0;
    if (fread(&cnt, sizeof(cnt), 1, f) != 1 || cnt > 4096) {
        fclose(f);
        return;
    }
    size_t r = fread(s_lib_cache, sizeof(SwitchLibCacheEntry), cnt, f);
    s_lib_cache_count = (int)r;
    fclose(f);
}

static void lib_cache_save(void)
{
    char conf_dir[512];
    char cpath[512];
    get_cache_path(cpath, sizeof(cpath));
    if (launchDir[0] != '\0' && strcmp(launchDir, ".") != 0) {
        snprintf(conf_dir, sizeof(conf_dir), "%s/conf", launchDir);
        ftp_ensure_dir(conf_dir);
    }
    mkdir("./conf", 0777);
    FILE *f = fopen(cpath, "wb");
    if (!f) {
        f = fopen("./conf/game_library.cache", "wb");
    }
    if (!f) return;
    fwrite("U4LC", 1, 4, f);
    uint32_t ver = 1;
    fwrite(&ver, sizeof(ver), 1, f);
    uint32_t cnt = (uint32_t)s_lib_cache_count;
    fwrite(&cnt, sizeof(cnt), 1, f);
    if (cnt > 0) {
        fwrite(s_lib_cache, sizeof(SwitchLibCacheEntry), cnt, f);
    }
    fclose(f);
    s_lib_cache_modified = false;
}

static int lib_cache_find(const char *path)
{
    if (!path) return -1;
    for (int i = 0; i < s_lib_cache_count; i++) {
        if (strcmp(s_lib_cache[i].path, path) == 0)
            return i;
    }
    return -1;
}

void switch_library_mark_dirty(void)
{
    s_lib_refresh_requested = 1;
}

static int s_lib_sort_desc = 0;
static int s_lib_chip = 0;

static int compare_lib_games(const void *a, const void *b)
{
    const SwitchLibGame *ga = (const SwitchLibGame *)a;
    const SwitchLibGame *gb = (const SwitchLibGame *)b;
    int r = strcasecmp(ga->title, gb->title);
    return s_lib_sort_desc ? -r : r;
}

#define LIB_CHIP_COUNT 10

static int lib_filter_to_chip(int f)
{
    switch (f) {
        case 1: return 3;
        case 2: return 4;
        case 3: return 5;
        case 4: return 6;
        case 5: return 7;
        case 6: return 8;
        case 7: return 9;
        case 8: return 2;
        default: return 0;
    }
}

static void lib_apply_filter_chip(int chip)
{
    static const int chip_filter[LIB_CHIP_COUNT] = { 0, 0, 8, 1, 2, 3, 4, 5, 6, 7 };
    if (chip < 0) chip = 0;
    if (chip >= LIB_CHIP_COUNT) chip = LIB_CHIP_COUNT - 1;
    s_lib_chip = chip;
    if (chip == 1) {
        s_lib_sort_desc = !s_lib_sort_desc;
        if (s_lib_game_count > 1)
            qsort(s_lib_games, s_lib_game_count, sizeof(SwitchLibGame), compare_lib_games);
        return;
    }
    s_lib_filter = chip_filter[chip];
}

static void lib_draw_filter_bar(float x, float y, float w, float h, bool focused)
{
    static const char *labels[LIB_CHIP_COUNT] = { "ALL", "A-Z", "FAV", "ADF", "ZIP", "M3U", "WHD", "LHA", "CD32", "HDF" };
    char az[8];
    snprintf(az, sizeof(az), "%s", s_lib_sort_desc ? "Z-A" : "A-Z");

    const float gap = 3.0f;
    const float avail = w - 8.0f;
    float scale = 0.58f;
    float slot_w = (avail - gap * (LIB_CHIP_COUNT - 1)) / (float)LIB_CHIP_COUNT;

    float widest = 0.0f;
    for (int i = 0; i < LIB_CHIP_COUNT; i++) {
        const char *lbl = (i == 1) ? az : labels[i];
        float tw = (float)switch_get_text_width(scale, lbl);
        if (tw > widest) widest = tw;
    }
    if (widest > slot_w - 4.0f) {
        float k = (slot_w - 4.0f) / widest;
        if (k < 1.0f) {
            scale *= k;
            if (scale < 0.40f) scale = 0.40f;
        }
    }

    float cx = x + 4.0f;
    for (int i = 0; i < LIB_CHIP_COUNT; i++) {
        const char *lbl = (i == 1) ? az : labels[i];
        bool active = (i == s_lib_chip);
        unsigned int bg = active ? (focused ? SWITCH_COLOR_FOCUS_BORDER : SWITCH_COLOR_CYAN) : RGBA8(10, 26, 44, 255);
        unsigned int border = active ? SWITCH_COLOR_FOCUS_BORDER : (focused ? SWITCH_COLOR_CYAN : SWITCH_COLOR_CYAN_DIM);
        switch_draw_rounded_rect(cx, y + 2.0f, slot_w, h - 4.0f, 4.0f, bg);
        switch_draw_rounded_rect_outline(cx, y + 2.0f, slot_w, h - 4.0f, 4.0f, 1.0f, border);
        switch_draw_text_centered(cx + slot_w * 0.5f, y + 4.0f, active ? SWITCH_COLOR_TEXT_DARK : SWITCH_COLOR_TEXT_MUTED, scale, lbl);
        cx += slot_w + gap;
    }
}

static const char *lib_strip_sdmc(const char *p)
{
    if (!p) return "";
    if (strncmp(p, "sdmc:/", 6) == 0)
        return p + 5;
    return p;
}

static bool lib_path_equal(const char *a, const char *b)
{
    return strcmp(lib_strip_sdmc(a), lib_strip_sdmc(b)) == 0;
}

static bool lib_should_skip_subdir(const char *name, bool skip_roms_child)
{
    if (!name || name[0] == '\0')
        return true;
    if (skip_roms_child && strcasecmp(name, "roms") == 0)
        return true;
    return (strcasecmp(name, "covers") == 0 ||
            strcasecmp(name, "save") == 0 ||
            strcasecmp(name, "saves") == 0 ||
            strcasecmp(name, "kickstarts") == 0 ||
            strcasecmp(name, "data") == 0 ||
            strcasecmp(name, "conf") == 0 ||
            strcasecmp(name, "screenshots") == 0 ||
            strcasecmp(name, "thumbs") == 0 ||
            strcasecmp(name, "tmp") == 0 ||
            strcasecmp(name, "backups") == 0 ||
            strcasecmp(name, "whdload") == 0 ||
            strcasecmp(name, "C") == 0 ||
            strcasecmp(name, "S") == 0 ||
            strcasecmp(name, "Devs") == 0 ||
            strcasecmp(name, "Libs") == 0);
}

static void switch_try_add_rom_dir(const char *raw, bool legacy_root, char dirs[][512], bool is_legacy_root[], dev_t *devs, ino_t *inos, int *count, int max_dirs)
{
    if (!raw || raw[0] == '\0' || *count >= max_dirs)
        return;
    char clean[512];
    strncpy(clean, raw, sizeof(clean) - 1);
    clean[sizeof(clean) - 1] = '\0';
    size_t len = strlen(clean);
    while (len > 1 && clean[len - 1] == '/') {
        if (strncmp(clean, "sdmc:/", 6) == 0 && len == 6)
            break;
        clean[--len] = '\0';
    }
    struct stat st;
    if (stat(clean, &st) != 0 || !S_ISDIR(st.st_mode))
        return;
    for (int i = 0; i < *count; i++) {
        if (lib_path_equal(dirs[i], clean))
            return;
        if (st.st_ino != 0 && inos[i] != 0 && devs[i] == st.st_dev && inos[i] == st.st_ino)
            return;
    }
    strncpy(dirs[*count], clean, 511);
    dirs[*count][511] = '\0';
    is_legacy_root[*count] = legacy_root;
    devs[*count] = st.st_dev;
    inos[*count] = st.st_ino;
    (*count)++;
}

static int switch_collect_rom_dirs(char dirs[][512], bool is_legacy_root[], int max_dirs)
{
    int count = 0;
    dev_t devs[32];
    ino_t inos[32];
    if (max_dirs > 32)
        max_dirs = 32;

    switch_try_add_rom_dir(s_lib_rom_dir, false, dirs, is_legacy_root, devs, inos, &count, max_dirs);
    switch_try_add_rom_dir("./roms", false, dirs, is_legacy_root, devs, inos, &count, max_dirs);
    if (currentDir[0] != '\0')
        switch_try_add_rom_dir(currentDir, false, dirs, is_legacy_root, devs, inos, &count, max_dirs);

    static const char *rom_subdirs[] = {
        "./uae4all/roms",
        "./uae4all2/roms",
        "./uae4all2hd/roms",
        "/switch/uae4all/roms",
        "sdmc:/switch/uae4all/roms",
        "/switch/uae4all2/roms",
        "sdmc:/switch/uae4all2/roms",
        "/switch/uae4all2hd/roms",
        "sdmc:/switch/uae4all2hd/roms",
        "/switch/amiganexus/roms",
        "sdmc:/switch/amiganexus/roms",
        "/uae4all/roms",
        "sdmc:/uae4all/roms",
        "/uae4all2/roms",
        "sdmc:/uae4all2/roms",
        "/uae4all2hd/roms",
        "sdmc:/uae4all2hd/roms",
        NULL
    };
    for (int i = 0; rom_subdirs[i]; i++)
        switch_try_add_rom_dir(rom_subdirs[i], false, dirs, is_legacy_root, devs, inos, &count, max_dirs);

    static const char *legacy_roots[] = {
        "/switch/uae4all",
        "sdmc:/switch/uae4all",
        "/switch/uae4all2",
        "sdmc:/switch/uae4all2",
        "/switch/uae4all2hd",
        "sdmc:/switch/uae4all2hd",
        "/uae4all",
        "sdmc:/uae4all",
        "/uae4all2",
        "sdmc:/uae4all2",
        "/uae4all2hd",
        "sdmc:/uae4all2hd",
        NULL
    };
    for (int i = 0; legacy_roots[i]; i++)
        switch_try_add_rom_dir(legacy_roots[i], true, dirs, is_legacy_root, devs, inos, &count, max_dirs);

    return count;
}

static volatile int s_scan_skip_requested = 0;

void switch_scan_poll_skip(void)
{
    if (s_scan_skip_requested)
        return;
    if (switch_gui_scan_skip_requested())
        s_scan_skip_requested = 1;
}

static int count_dir_entries(const char *dir_path, int depth, bool skip_roms_child, bool is_splash)
{
    if (!dir_path || dir_path[0] == '\0' || depth > 2 || s_scan_skip_requested)
        return 0;
    DIR *d = opendir(dir_path);
    if (!d)
        return 0;
    int count = 0;
    int poll = 0;
    struct dirent *ent;
    while (!s_scan_skip_requested && (ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.')
            continue;
        if ((++poll & 7) == 0) {
            if (is_splash)
                switch_scan_poll_skip();
        }
        if (s_scan_skip_requested)
            break;
        char full[512];
        snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 2 && !lib_should_skip_subdir(ent->d_name, skip_roms_child && depth == 0)) {
                count += count_dir_entries(full, depth + 1, false, is_splash);
            }
        } else {
            count++;
        }
    }
    closedir(d);
    return count;
}

static float s_splash_ball_angle = 0.0f;
static float s_splash_bounce_frame = 0.0f;

static void report_scan_progress(bool is_splash, float fraction, const char *status, const char *item_name)
{
    if (fraction < 0.0f) fraction = 0.0f;
    if (fraction > 1.0f) fraction = 1.0f;
    if (is_splash) {
        switch_scan_poll_skip();
        s_splash_bounce_frame += 1.0f;
        float bounce = fabsf(sinf(s_splash_bounce_frame * 0.12f));
        s_splash_ball_angle += 0.08f;
        switch_gui_draw_splash_progress(fraction, status, s_splash_ball_angle, bounce);
    } else {
        switch_gui_draw_progress("Scanning Game Library...", status, fraction, item_name);
    }
}

static int switch_chd_is_cdrom(const char *path)
{
    chd_file *chd = NULL;
    char meta[512];
    uint32_t meta_len = 0;
    int is_cd = 0;

    if (!path || chd_open(path, CHD_OPEN_READ, NULL, &chd) != CHDERR_NONE || !chd)
        return 0;
    if (chd_get_metadata(chd, CDROM_TRACK_METADATA2_TAG, 0, meta, sizeof(meta) - 1, &meta_len, NULL, NULL) == CHDERR_NONE)
        is_cd = 1;
    else if (chd_get_metadata(chd, CDROM_TRACK_METADATA_TAG, 0, meta, sizeof(meta) - 1, &meta_len, NULL, NULL) == CHDERR_NONE)
        is_cd = 1;
    else if (chd_get_metadata(chd, GDROM_TRACK_METADATA_TAG, 0, meta, sizeof(meta) - 1, &meta_len, NULL, NULL) == CHDERR_NONE)
        is_cd = 1;
    chd_close(chd);
    return is_cd;
}

static void lib_scan_directory(const char *dir_path, int depth, int *processed, int total, bool is_splash, bool skip_roms_child)
{
    if (!dir_path || s_lib_game_count >= 4096)
        return;
    DIR *d = opendir(dir_path);
    if (!d)
        return;
    struct dirent *ent;
    int poll = 0;
    while (s_lib_game_count < 4096 && !s_scan_skip_requested && (ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.')
            continue;
        if ((++poll & 7) == 0)
            switch_scan_poll_skip();
        if (s_scan_skip_requested)
            break;
        char full[512];
        snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 2 && !lib_should_skip_subdir(ent->d_name, skip_roms_child && depth == 0)) {
                lib_scan_directory(full, depth + 1, processed, total, is_splash, false);
            }
            continue;
        }

        if (processed && total > 0) {
            (*processed)++;
            int step = (total > 100) ? (total / 40) : 4;
            if (step < 2) step = 2;
            if (((*processed) % step) == 0 || (*processed) == total) {
                float frac = (float)(*processed) / (float)total;
                if (is_splash) {
                    frac = 0.20f + frac * 0.75f;
                }
                if (frac > 0.98f) frac = 0.98f;
                char sub[128];
                snprintf(sub, sizeof(sub), "Scanning games: %d / %d (%d%%)", *processed, total, (int)(frac * 100.0f));
                report_scan_progress(is_splash, frac, sub, ent->d_name);
            }
        }

        const char *dot = strrchr(ent->d_name, '.');
        if (!dot)
            continue;
        SwitchLibGameType gtype;
        if (strcasecmp(dot, ".adf") == 0 ||
            strcasecmp(dot, ".adz") == 0 ||
            strcasecmp(dot, ".ipf") == 0 ||
            strcasecmp(dot, ".dms") == 0) {
            gtype = SWITCH_LIB_FLOPPY;
        } else if (strcasecmp(dot, ".m3u") == 0) {
            gtype = SWITCH_LIB_M3U;
        } else if (strcasecmp(dot, ".lha") == 0 ||
                   strcasecmp(dot, ".lzh") == 0) {
            gtype = SWITCH_LIB_LHA;
        } else if (strcasecmp(dot, ".zip") == 0 ||
                   strcasecmp(dot, ".7z") == 0) {
            gtype = SWITCH_LIB_ZIP;
        } else if (strcasecmp(dot, ".chd") == 0) {
            gtype = switch_chd_is_cdrom(full) ? SWITCH_LIB_CD32 : SWITCH_LIB_HDF;
        } else if (strcasecmp(dot, ".iso") == 0 ||
                   strcasecmp(dot, ".cue") == 0 ||
                   strcasecmp(dot, ".bin") == 0 ||
                   strcasecmp(dot, ".img") == 0) {
            gtype = SWITCH_LIB_CD32;
        } else if (strcasecmp(dot, ".hdf") == 0) {
            gtype = SWITCH_LIB_HDF;
        } else {
            continue;
        }

        bool duplicate = false;
        for (int ex = 0; ex < s_lib_game_count; ex++) {
            if (lib_path_equal(s_lib_games[ex].path, full)) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;

        SwitchLibGame *g = &s_lib_games[s_lib_game_count];
        strncpy(g->path, full, sizeof(g->path) - 1);
        g->path[sizeof(g->path) - 1] = '\0';

        int c_idx = lib_cache_find(full);
        if (c_idx >= 0 &&
            s_lib_cache[c_idx].mtime == (int64_t)st.st_mtime &&
            s_lib_cache[c_idx].size == (int64_t)st.st_size) {
            g->type = (SwitchLibGameType)s_lib_cache[c_idx].type;
            g->model = s_lib_cache[c_idx].model;
            strncpy(g->title, s_lib_cache[c_idx].title, sizeof(g->title) - 1);
            g->title[sizeof(g->title) - 1] = '\0';
        } else {
            g->type = gtype;
            size_t title_len = (size_t)(dot - ent->d_name);
            if (title_len >= sizeof(g->title))
                title_len = sizeof(g->title) - 1;
            strncpy(g->title, ent->d_name, title_len);
            g->title[title_len] = '\0';
            if (gtype == SWITCH_LIB_FLOPPY || gtype == SWITCH_LIB_M3U || gtype == SWITCH_LIB_ZIP) {
                g->model = switch_detect_floppy_profile(full, g->title);
            } else if (gtype == SWITCH_LIB_CD32) {
                g->model = 3;
            } else {
                g->model = 2;
            }
            if (c_idx >= 0) {
                strncpy(s_lib_cache[c_idx].title, g->title, sizeof(s_lib_cache[c_idx].title) - 1);
                s_lib_cache[c_idx].title[sizeof(s_lib_cache[c_idx].title) - 1] = '\0';
                s_lib_cache[c_idx].type = (int32_t)g->type;
                s_lib_cache[c_idx].model = g->model;
                s_lib_cache[c_idx].mtime = (int64_t)st.st_mtime;
                s_lib_cache[c_idx].size = (int64_t)st.st_size;
                s_lib_cache_modified = true;
            } else if (s_lib_cache_count < 4096) {
                strncpy(s_lib_cache[s_lib_cache_count].path, full, sizeof(s_lib_cache[s_lib_cache_count].path) - 1);
                s_lib_cache[s_lib_cache_count].path[sizeof(s_lib_cache[s_lib_cache_count].path) - 1] = '\0';
                strncpy(s_lib_cache[s_lib_cache_count].title, g->title, sizeof(s_lib_cache[s_lib_cache_count].title) - 1);
                s_lib_cache[s_lib_cache_count].title[sizeof(s_lib_cache[s_lib_cache_count].title) - 1] = '\0';
                s_lib_cache[s_lib_cache_count].type = (int32_t)g->type;
                s_lib_cache[s_lib_cache_count].model = g->model;
                s_lib_cache[s_lib_cache_count].mtime = (int64_t)st.st_mtime;
                s_lib_cache[s_lib_cache_count].size = (int64_t)st.st_size;
                s_lib_cache_count++;
                s_lib_cache_modified = true;
            }
        }
        s_lib_game_count++;
    }
    closedir(d);
}

static void lib_rescan_internal(bool is_splash)
{
    s_scan_skip_requested = 0;
    report_scan_progress(is_splash, 0.05f, "Loading ROM configuration...", "");
    lib_load_rom_dir();
    lib_cache_load();
    s_lib_game_count = 0;

    report_scan_progress(is_splash, 0.10f, "Scanning WHDLoad titles...", "");
    static char whd_names[4096][128];
    int whd_count = switch_whdload_list(whd_names, 4096);

    char scan_dirs[32][512];
    bool scan_is_root[32];
    int scan_dir_count = switch_collect_rom_dirs(scan_dirs, scan_is_root, 32);

    report_scan_progress(is_splash, 0.15f, "Counting files in ROM directories...", "");
    int rom_entries = 0;
    for (int sd = 0; sd < scan_dir_count && !s_scan_skip_requested; sd++) {
        rom_entries += count_dir_entries(scan_dirs[sd], 0, scan_is_root[sd], is_splash);
    }

    int total_items = whd_count + rom_entries;
    if (total_items < 1) total_items = 1;
    int processed = 0;

    for (int i = 0; i < whd_count && s_lib_game_count < 4096 && !s_scan_skip_requested; i++) {
        if ((i & 7) == 0)
            switch_scan_poll_skip();
        if (s_scan_skip_requested)
            break;
        SwitchLibGame *g = &s_lib_games[s_lib_game_count];
        g->type = SWITCH_LIB_WHDLOAD;
        g->model = switch_whdload_is_aga(whd_names[i]) ? 2 : 0;
        strncpy(g->title, whd_names[i], sizeof(g->title) - 1);
        g->title[sizeof(g->title) - 1] = '\0';
        snprintf(g->path, sizeof(g->path), "%s/%s", switch_whdload_game_root(whd_names[i]), whd_names[i]);
        s_lib_game_count++;
        processed++;

        int whd_step = (whd_count > 100) ? (whd_count / 20) : 4;
        if (whd_step < 2) whd_step = 2;
        if ((i % whd_step) == 0 || i == whd_count - 1) {
            float frac = (float)processed / (float)total_items;
            if (is_splash) frac = 0.20f + frac * 0.75f;
            if (frac > 0.98f) frac = 0.98f;
            char sub[128];
            snprintf(sub, sizeof(sub), "Scanning games: %d / %d (%d%%)", processed, total_items, (int)(frac * 100.0f));
            report_scan_progress(is_splash, frac, sub, whd_names[i]);
        }
    }

    for (int sd = 0; sd < scan_dir_count && !s_scan_skip_requested; sd++) {
        lib_scan_directory(scan_dirs[sd], 0, &processed, total_items, is_splash, scan_is_root[sd]);
    }

    if (s_scan_skip_requested) {
        if (s_lib_game_count > 1)
            qsort(s_lib_games, s_lib_game_count, sizeof(SwitchLibGame), compare_lib_games);
        if (s_lib_cache_count == 0 && s_lib_game_count > 0) {
            s_lib_cache_count = 0;
            for (int i = 0; i < s_lib_game_count && s_lib_cache_count < 4096; i++) {
                strncpy(s_lib_cache[s_lib_cache_count].path, s_lib_games[i].path, sizeof(s_lib_cache[s_lib_cache_count].path) - 1);
                s_lib_cache[s_lib_cache_count].path[sizeof(s_lib_cache[s_lib_cache_count].path) - 1] = '\0';
                strncpy(s_lib_cache[s_lib_cache_count].title, s_lib_games[i].title, sizeof(s_lib_cache[s_lib_cache_count].title) - 1);
                s_lib_cache[s_lib_cache_count].title[sizeof(s_lib_cache[s_lib_cache_count].title) - 1] = '\0';
                s_lib_cache[s_lib_cache_count].type = (int32_t)s_lib_games[i].type;
                s_lib_cache[s_lib_cache_count].model = s_lib_games[i].model;
                s_lib_cache[s_lib_cache_count].mtime = 0;
                s_lib_cache[s_lib_cache_count].size = 0;
                s_lib_cache_count++;
            }
            lib_cache_save();
        }
        s_lib_scanned = true;
        return;
    }

    report_scan_progress(is_splash, 0.98f, "Sorting games alphabetically...", "");
    if (s_lib_game_count > 1) {
        qsort(s_lib_games, s_lib_game_count, sizeof(SwitchLibGame), compare_lib_games);
    }

    static SwitchLibCacheEntry new_cache[4096];
    int new_cache_count = 0;
    for (int i = 0; i < s_lib_game_count && new_cache_count < 4096; i++) {
        int c_idx = lib_cache_find(s_lib_games[i].path);
        if (c_idx >= 0) {
            new_cache[new_cache_count] = s_lib_cache[c_idx];
            new_cache[new_cache_count].model = s_lib_games[i].model;
            new_cache_count++;
        } else {
            strncpy(new_cache[new_cache_count].path, s_lib_games[i].path, sizeof(new_cache[new_cache_count].path) - 1);
            new_cache[new_cache_count].path[sizeof(new_cache[new_cache_count].path) - 1] = '\0';
            strncpy(new_cache[new_cache_count].title, s_lib_games[i].title, sizeof(new_cache[new_cache_count].title) - 1);
            new_cache[new_cache_count].title[sizeof(new_cache[new_cache_count].title) - 1] = '\0';
            new_cache[new_cache_count].type = (int32_t)s_lib_games[i].type;
            new_cache[new_cache_count].model = s_lib_games[i].model;
            struct stat st;
            if (stat(s_lib_games[i].path, &st) == 0) {
                new_cache[new_cache_count].mtime = (int64_t)st.st_mtime;
                new_cache[new_cache_count].size = (int64_t)st.st_size;
            } else {
                new_cache[new_cache_count].mtime = 0;
                new_cache[new_cache_count].size = 0;
            }
            new_cache_count++;
        }
    }
    memcpy(s_lib_cache, new_cache, sizeof(SwitchLibCacheEntry) * new_cache_count);
    s_lib_cache_count = new_cache_count;
    lib_cache_save();

    char fin[128];
    snprintf(fin, sizeof(fin), "Scan finished: %d games found", s_lib_game_count);
    report_scan_progress(is_splash, 1.0f, fin, "");
    SDL_Delay(250);

    s_lib_scanned = true;
}

static void lib_rescan(void)
{
    lib_rescan_internal(false);
}

static void lib_splash_progress(int processed, int total, const char *phase, float frac_from, float frac_to)
{
    if (total < 1)
        total = 1;
    if (processed < 0)
        processed = 0;
    if (processed > total)
        processed = total;
    if (processed != total && (processed % 16) != 0)
        return;
    float p = (float)processed / (float)total;
    if (p < 0.0f) p = 0.0f;
    if (p > 1.0f) p = 1.0f;
    float frac = frac_from + (frac_to - frac_from) * p;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 0.98f) frac = 0.98f;
    char sub[128];
    snprintf(sub, sizeof(sub), "%s: %d / %d (%d%%)", phase, processed, total, (int)(frac * 100.0f));
    report_scan_progress(true, frac, sub, "");
}

static void lib_fast_scan_dir(const char *dir_path, int depth, bool *modified, bool skip_roms_child)
{
    if (!dir_path || dir_path[0] == '\0' || depth > 2 || s_lib_game_count >= 4096)
        return;
    DIR *d = opendir(dir_path);
    if (!d)
        return;
    struct dirent *ent;
    int poll = 0;
    while (s_lib_game_count < 4096 && !s_scan_skip_requested && (ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.')
            continue;
        if ((++poll & 7) == 0)
            switch_scan_poll_skip();
        if (s_scan_skip_requested)
            break;
        char full[512];
        snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 2 && !lib_should_skip_subdir(ent->d_name, skip_roms_child && depth == 0)) {
                lib_fast_scan_dir(full, depth + 1, modified, false);
            }
            continue;
        }

        const char *dot = strrchr(ent->d_name, '.');
        if (!dot)
            continue;
        SwitchLibGameType gtype;
        if (strcasecmp(dot, ".adf") == 0 ||
            strcasecmp(dot, ".adz") == 0 ||
            strcasecmp(dot, ".ipf") == 0 ||
            strcasecmp(dot, ".dms") == 0) {
            gtype = SWITCH_LIB_FLOPPY;
        } else if (strcasecmp(dot, ".m3u") == 0) {
            gtype = SWITCH_LIB_M3U;
        } else if (strcasecmp(dot, ".lha") == 0 ||
                   strcasecmp(dot, ".lzh") == 0) {
            gtype = SWITCH_LIB_LHA;
        } else if (strcasecmp(dot, ".zip") == 0 ||
                   strcasecmp(dot, ".7z") == 0) {
            gtype = SWITCH_LIB_ZIP;
        } else if (strcasecmp(dot, ".chd") == 0) {
            gtype = switch_chd_is_cdrom(full) ? SWITCH_LIB_CD32 : SWITCH_LIB_HDF;
        } else if (strcasecmp(dot, ".iso") == 0 ||
                   strcasecmp(dot, ".cue") == 0 ||
                   strcasecmp(dot, ".bin") == 0 ||
                   strcasecmp(dot, ".img") == 0) {
            gtype = SWITCH_LIB_CD32;
        } else if (strcasecmp(dot, ".hdf") == 0) {
            gtype = SWITCH_LIB_HDF;
        } else {
            continue;
        }

        int c_idx = lib_cache_find(full);
        if (c_idx >= 0)
            continue;

        bool duplicate = false;
        for (int ex = 0; ex < s_lib_game_count; ex++) {
            if (lib_path_equal(s_lib_games[ex].path, full)) {
                duplicate = true;
                break;
            }
        }
        if (duplicate)
            continue;

        SwitchLibGame *g = &s_lib_games[s_lib_game_count];
        strncpy(g->path, full, sizeof(g->path) - 1);
        g->path[sizeof(g->path) - 1] = '\0';
        g->type = gtype;
        size_t title_len = (size_t)(dot - ent->d_name);
        if (title_len >= sizeof(g->title))
            title_len = sizeof(g->title) - 1;
        strncpy(g->title, ent->d_name, title_len);
        g->title[title_len] = '\0';
        if (gtype == SWITCH_LIB_FLOPPY || gtype == SWITCH_LIB_M3U || gtype == SWITCH_LIB_ZIP) {
            g->model = switch_detect_floppy_profile(full, g->title);
        } else if (gtype == SWITCH_LIB_CD32) {
            g->model = 3;
        } else {
            g->model = 2;
        }

        if (s_lib_cache_count < 4096) {
            strncpy(s_lib_cache[s_lib_cache_count].path, full, sizeof(s_lib_cache[s_lib_cache_count].path) - 1);
            s_lib_cache[s_lib_cache_count].path[sizeof(s_lib_cache[s_lib_cache_count].path) - 1] = '\0';
            strncpy(s_lib_cache[s_lib_cache_count].title, g->title, sizeof(s_lib_cache[s_lib_cache_count].title) - 1);
            s_lib_cache[s_lib_cache_count].title[sizeof(s_lib_cache[s_lib_cache_count].title) - 1] = '\0';
            s_lib_cache[s_lib_cache_count].type = (int32_t)g->type;
            s_lib_cache[s_lib_cache_count].model = g->model;
            s_lib_cache[s_lib_cache_count].mtime = (int64_t)st.st_mtime;
            s_lib_cache[s_lib_cache_count].size = (int64_t)st.st_size;
            s_lib_cache_count++;
        }
        s_lib_game_count++;
        if (modified) *modified = true;
    }
    closedir(d);
}

void switch_library_initial_load(void)
{
    s_scan_skip_requested = 0;
    meta_db_load("./data/gameinfo/games.json");

    lib_load_rom_dir();
    lib_cache_load();
    if (s_lib_cache_count == 0) {
        lib_rescan_internal(true);
        return;
    }

    if (!mainMenu_libraryAutoScan && s_lib_cache_count > 0) {
        s_lib_game_count = 0;
        for (int i = 0; i < s_lib_cache_count && s_lib_game_count < 4096; i++) {
            s_lib_games[s_lib_game_count].type = (SwitchLibGameType)s_lib_cache[i].type;
            s_lib_games[s_lib_game_count].model = s_lib_cache[i].model;
            strncpy(s_lib_games[s_lib_game_count].title, s_lib_cache[i].title, sizeof(s_lib_games[s_lib_game_count].title) - 1);
            s_lib_games[s_lib_game_count].title[sizeof(s_lib_games[s_lib_game_count].title) - 1] = '\0';
            strncpy(s_lib_games[s_lib_game_count].path, s_lib_cache[i].path, sizeof(s_lib_games[s_lib_game_count].path) - 1);
            s_lib_games[s_lib_game_count].path[sizeof(s_lib_games[s_lib_game_count].path) - 1] = '\0';
            s_lib_game_count++;
        }
        if (s_lib_game_count > 1)
            qsort(s_lib_games, s_lib_game_count, sizeof(SwitchLibGame), compare_lib_games);
        report_scan_progress(true, 1.0f, "Ready (Cached Library)", "");
        SDL_Delay(60);
        s_lib_scanned = true;
        return;
    }

    report_scan_progress(true, 0.20f, "Loading game library...", "");

    s_lib_game_count = 0;
    for (int i = 0; i < s_lib_cache_count && s_lib_game_count < 4096; i++) {
        s_lib_games[s_lib_game_count].type = (SwitchLibGameType)s_lib_cache[i].type;
        s_lib_games[s_lib_game_count].model = s_lib_cache[i].model;
        strncpy(s_lib_games[s_lib_game_count].title, s_lib_cache[i].title, sizeof(s_lib_games[s_lib_game_count].title) - 1);
        s_lib_games[s_lib_game_count].title[sizeof(s_lib_games[s_lib_game_count].title) - 1] = '\0';
        strncpy(s_lib_games[s_lib_game_count].path, s_lib_cache[i].path, sizeof(s_lib_games[s_lib_game_count].path) - 1);
        s_lib_games[s_lib_game_count].path[sizeof(s_lib_games[s_lib_game_count].path) - 1] = '\0';
        s_lib_game_count++;
    }
    switch_scan_poll_skip();

    bool modified = false;
    if (!s_scan_skip_requested) {
        report_scan_progress(true, 0.40f, "Checking WHDLoad titles...", "");
        static char whd_names[4096][128];
        int whd_count = switch_whdload_list(whd_names, 4096);
        for (int i = 0; i < whd_count && s_lib_game_count < 4096 && !s_scan_skip_requested; i++) {
            if ((i & 7) == 0)
                switch_scan_poll_skip();
            if (s_scan_skip_requested)
                break;
            char full_whd[512];
            snprintf(full_whd, sizeof(full_whd), "%s/%s", switch_whdload_game_root(whd_names[i]), whd_names[i]);
            if (lib_cache_find(full_whd) >= 0)
                continue;
            bool dup = false;
            for (int ex = 0; ex < s_lib_game_count; ex++) {
                if (strcmp(s_lib_games[ex].path, full_whd) == 0) {
                    dup = true;
                    break;
                }
            }
            if (dup)
                continue;
            SwitchLibGame *g = &s_lib_games[s_lib_game_count];
            g->type = SWITCH_LIB_WHDLOAD;
            g->model = switch_whdload_is_aga(whd_names[i]) ? 2 : 0;
            strncpy(g->title, whd_names[i], sizeof(g->title) - 1);
            g->title[sizeof(g->title) - 1] = '\0';
            strncpy(g->path, full_whd, sizeof(g->path) - 1);
            g->path[sizeof(g->path) - 1] = '\0';
            s_lib_game_count++;
            modified = true;
            lib_splash_progress(i, whd_count, "Checking WHDLoad titles", 0.40f, 0.55f);
        }
    }

    if (!s_scan_skip_requested) {
        report_scan_progress(true, 0.55f, "Checking ROM folders...", "");
        char fast_dirs[32][512];
        bool fast_is_root[32];
        int fast_dir_count = switch_collect_rom_dirs(fast_dirs, fast_is_root, 32);
        for (int fd = 0; fd < fast_dir_count && !s_scan_skip_requested; fd++) {
            lib_fast_scan_dir(fast_dirs[fd], 0, &modified, fast_is_root[fd]);
        }
    }

    bool removed = false;
    int dst = 0;
    if (!s_scan_skip_requested) {
        for (int src = 0; src < s_lib_game_count; src++) {
            if ((src & 7) == 0)
                switch_scan_poll_skip();
            if (s_scan_skip_requested)
                break;
            struct stat st_chk;
            if (stat(s_lib_games[src].path, &st_chk) != 0) {
                removed = true;
                lib_splash_progress(src, s_lib_game_count, "Verifying games", 0.60f, 0.85f);
                continue;
            }
            lib_splash_progress(src, s_lib_game_count, "Verifying games", 0.60f, 0.85f);
            if (dst != src) {
                s_lib_games[dst] = s_lib_games[src];
            }
            dst++;
        }
        if (!s_scan_skip_requested)
            s_lib_game_count = dst;
    }

    if (s_scan_skip_requested) {
        if (s_lib_game_count > 1)
            qsort(s_lib_games, s_lib_game_count, sizeof(SwitchLibGame), compare_lib_games);
        s_lib_scanned = true;
        return;
    }

    report_scan_progress(true, 0.88f, "Updating library cache...", "");
    if (modified || removed) {
        if (s_lib_game_count > 1) {
            qsort(s_lib_games, s_lib_game_count, sizeof(SwitchLibGame), compare_lib_games);
        }
        s_lib_cache_count = 0;
        for (int i = 0; i < s_lib_game_count && s_lib_cache_count < 4096; i++) {
            strncpy(s_lib_cache[s_lib_cache_count].path, s_lib_games[i].path, sizeof(s_lib_cache[s_lib_cache_count].path) - 1);
            s_lib_cache[s_lib_cache_count].path[sizeof(s_lib_cache[s_lib_cache_count].path) - 1] = '\0';
            strncpy(s_lib_cache[s_lib_cache_count].title, s_lib_games[i].title, sizeof(s_lib_cache[s_lib_cache_count].title) - 1);
            s_lib_cache[s_lib_cache_count].title[sizeof(s_lib_cache[s_lib_cache_count].title) - 1] = '\0';
            s_lib_cache[s_lib_cache_count].type = (int32_t)s_lib_games[i].type;
            s_lib_cache[s_lib_cache_count].model = s_lib_games[i].model;
            struct stat st;
            if (stat(s_lib_games[i].path, &st) == 0) {
                s_lib_cache[s_lib_cache_count].mtime = (int64_t)st.st_mtime;
                s_lib_cache[s_lib_cache_count].size = (int64_t)st.st_size;
            } else {
                s_lib_cache[s_lib_cache_count].mtime = 0;
                s_lib_cache[s_lib_cache_count].size = 0;
            }
            s_lib_cache_count++;
        }
        lib_cache_save();
    }

    char fin[128];
    snprintf(fin, sizeof(fin), "Ready: %d games loaded from cache", s_lib_game_count);
    report_scan_progress(true, 1.0f, fin, "");
    SDL_Delay(100);
    s_lib_scanned = true;
}

static float s_lib_cover_angle = 0.0f;
static SDL_Surface *s_vision_scaled_cover = NULL;
static int s_last_lib_selected_item = -1;
static int s_lib_cached_has_cfg = 0;
static int s_lib_cover_pending = -1;
static int s_lib_cover_wait = 0;

static SDL_Surface *switch_prescale_surface(SDL_Surface *raw, float box_w, float box_h)
{
    if (!raw || !prSDLScreen || raw->w <= 0 || raw->h <= 0) return NULL;
    SDL_Surface *conv = SDL_DisplayFormat(raw);
    if (!conv) return NULL;

    float sw = (float)conv->w;
    float sh = (float)conv->h;
    float sx = box_w / sw;
    float sy = box_h / sh;
    float sc = (sx < sy) ? sx : sy;
    if (sc > 2.0f) sc = 2.0f;

    int dw = (int)(sw * sc);
    int dh = (int)(sh * sc);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > (int)box_w) dw = (int)box_w;
    if (dh > (int)box_h) dh = (int)box_h;

    SDL_PixelFormat *pf = prSDLScreen->format;
    SDL_Surface *scaled = SDL_CreateRGBSurface(
        SDL_SWSURFACE, dw, dh, pf->BitsPerPixel,
        pf->Rmask, pf->Gmask, pf->Bmask, 0);
    if (!scaled) {
        SDL_FreeSurface(conv);
        return NULL;
    }

    SDL_Rect src_r = { 0, 0, (Uint16)conv->w, (Uint16)conv->h };
    SDL_Rect dst_r = { 0, 0, (Uint16)dw, (Uint16)dh };
    SDL_SoftStretch(conv, &src_r, scaled, &dst_r);
    SDL_FreeSurface(conv);
    return scaled;
}

static void lib_cover_unload(void)
{
    if (s_vision_scaled_cover) {
        SDL_FreeSurface(s_vision_scaled_cover);
        s_vision_scaled_cover = NULL;
    }
    cover_mgr_unload();
}

void switch_invalidate_cover_cache(void)
{
    lib_cover_unload();
    s_last_lib_selected_item = -1;
}

static void lib_cover_load(const char *title, const char *path)
{
    if (s_vision_scaled_cover) {
        SDL_FreeSurface(s_vision_scaled_cover);
        s_vision_scaled_cover = NULL;
    }
    if (!title || title[0] == '\0') {
        cover_mgr_unload();
        return;
    }
    cover_mgr_load(title, path);
    SDL_Surface *raw = cover_mgr_get();
    if (raw)
        s_vision_scaled_cover = switch_prescale_surface(raw, SWITCH_PREVIEW_W - 12.0f, SWITCH_PREVIEW_H - 12.0f);
}

static int lib_entry_has_config(const SwitchLibGame *g)
{
    if (!g) return 0;
    char cfg[300];
    cfg[0] = '\0';
    int from_dir = (g->type == SWITCH_LIB_WHDLOAD) ? 1 : 0;
    const char *name = from_dir ? g->title : g->path;
    if (!create_configfilename(cfg, (char *)name, from_dir))
        return 0;
    FILE *f = fopen(cfg, "rb");
    if (f) {
        fclose(f);
        return 1;
    }
    const char *cp = strstr(cfg, "/conf/");
    if (cp) {
        char alt[320];
        snprintf(alt, sizeof(alt), "./data/conf/%s", cp + 6);
        f = fopen(alt, "rb");
        if (f) {
            fclose(f);
            return 1;
        }
    }
    return 0;
}

static void lib_save_model_to_cache(const SwitchLibGame *g, int model)
{
    int c_idx = lib_cache_find(g->path);
    if (c_idx >= 0) {
        s_lib_cache[c_idx].model = model;
        lib_cache_save();
    } else if (s_lib_cache_count < 4096) {
        strncpy(s_lib_cache[s_lib_cache_count].path, g->path, sizeof(s_lib_cache[s_lib_cache_count].path) - 1);
        s_lib_cache[s_lib_cache_count].path[sizeof(s_lib_cache[s_lib_cache_count].path) - 1] = '\0';
        strncpy(s_lib_cache[s_lib_cache_count].title, g->title, sizeof(s_lib_cache[s_lib_cache_count].title) - 1);
        s_lib_cache[s_lib_cache_count].title[sizeof(s_lib_cache[s_lib_cache_count].title) - 1] = '\0';
        s_lib_cache[s_lib_cache_count].type = (int32_t)g->type;
        s_lib_cache[s_lib_cache_count].model = model;
        s_lib_cache[s_lib_cache_count].mtime = 0;
        s_lib_cache[s_lib_cache_count].size = 0;
        s_lib_cache_count++;
        lib_cache_save();
    }
}

static int lib_find_next_letter_index(const int *vis_index, int vis_count, int cur_vis, int direction)
{
    if (vis_count <= 1)
        return 0;
    char cur_c = (char)toupper((unsigned char)s_lib_games[vis_index[cur_vis]].title[0]);
    if (direction > 0) {
        for (int i = cur_vis + 1; i < vis_count; i++) {
            char c = (char)toupper((unsigned char)s_lib_games[vis_index[i]].title[0]);
            if (c != cur_c)
                return i;
        }
        return 0;
    } else {
        for (int i = cur_vis - 1; i >= 0; i--) {
            char c = (char)toupper((unsigned char)s_lib_games[vis_index[i]].title[0]);
            if (c != cur_c) {
                while (i > 0) {
                    char prev = (char)toupper((unsigned char)s_lib_games[vis_index[i - 1]].title[0]);
                    if (prev == c) i--;
                    else break;
                }
                return i;
            }
        }
        return vis_count - 1;
    }
}

static void lib_launch_game(SwitchInputState *input, SwitchLibGame *game)
{
    if (!game) return;
    switch_reset_config_preserved();
    if (game->type == SWITCH_LIB_FLOPPY || game->type == SWITCH_LIB_ZIP) {
        switch_unmount_cd32();
        if (emulating && uae4all_image_file0[0] != '\0') {
            int act = switch_show_disk_swap_dialog(game->title, game->model);
            if (act == 1) {
                m3u_clear();
                copy_drive_path(uae4all_image_file0, game->path);
                gui_update();
                char osd_msg[128];
                snprintf(osd_msg, sizeof(osd_msg), "INSERTED IN DF0: %s", game->title);
                switch_osd_show(osd_msg, 2500);
                mainMenu_case = MAIN_MENU_CASE_RUN;
                return;
            } else if (act >= 2) {
                int chosen_model = act - 2;
                game->model = chosen_model;
                lib_save_model_to_cache(game, chosen_model);
                vita_eject_all_floppies();
                vita_eject_all_hdf();
                m3u_clear();
                copy_drive_path(uae4all_image_file0, game->path);
                mainMenu_whdload_game[0] = '\0';
                uae4all_hard_dir[0] = '\0';
                mainMenu_bootHD = 0;
                reset_hdConf();
                switch_apply_floppy_model(chosen_model);
                gui_update();
                mainMenu_case = MAIN_MENU_CASE_RESET;
                return;
            } else {
                while (1) {
                    switch_gui_update_input(input);
                    if (!(input->pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
                        break;
                    SDL_Delay(10);
                }
                input->pressed = 0;
                input->held = 0;
                return;
            }
        }
        vita_eject_all_floppies();
        vita_eject_all_hdf();
        m3u_clear();
        copy_drive_path(uae4all_image_file0, game->path);
        mainMenu_whdload_game[0] = '\0';
        uae4all_hard_dir[0] = '\0';
        mainMenu_bootHD = 0;
        reset_hdConf();
        switch_apply_floppy_model(game->model);
        gui_update();
        mainMenu_case = MAIN_MENU_CASE_RESET;
        return;
    } else if (game->type == SWITCH_LIB_M3U) {
        switch_unmount_cd32();
        if (emulating && uae4all_image_file0[0] != '\0') {
            int act = switch_show_disk_swap_dialog(game->title, game->model);
            if (act == 1) {
                m3u_load(game->path);
                gui_update();
                switch_osd_show("M3U PLAYLIST LOADED IN DF0:", 2500);
                mainMenu_case = MAIN_MENU_CASE_RUN;
                return;
            } else if (act >= 2) {
                int chosen_model = act - 2;
                game->model = chosen_model;
                lib_save_model_to_cache(game, chosen_model);
                vita_eject_all_floppies();
                vita_eject_all_hdf();
                m3u_load(game->path);
                mainMenu_whdload_game[0] = '\0';
                uae4all_hard_dir[0] = '\0';
                mainMenu_bootHD = 0;
                reset_hdConf();
                switch_apply_floppy_model(chosen_model);
                gui_update();
                mainMenu_case = MAIN_MENU_CASE_RESET;
                return;
            } else {
                while (1) {
                    switch_gui_update_input(input);
                    if (!(input->pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
                        break;
                    SDL_Delay(10);
                }
                input->pressed = 0;
                input->held = 0;
                return;
            }
        }
        vita_eject_all_floppies();
        vita_eject_all_hdf();
        m3u_load(game->path);
        mainMenu_whdload_game[0] = '\0';
        uae4all_hard_dir[0] = '\0';
        mainMenu_bootHD = 0;
        reset_hdConf();
        switch_apply_floppy_model(game->model);
        gui_update();
        mainMenu_case = MAIN_MENU_CASE_RESET;
        return;
    } else if (game->type == SWITCH_LIB_LHA) {
        switch_unmount_cd32();
        char installed_path[512];
        installed_path[0] = '\0';
        if (switch_whdload_install_lha(game->path, installed_path, sizeof(installed_path))) {
            const char *folder = strrchr(installed_path, '/');
            folder = folder ? folder + 1 : installed_path;
            if (folder && folder[0] && switch_whdload_can_launch(folder)) {
                vita_eject_all_floppies();
                vita_eject_all_hdf();
                filesys_prepare_reset();
                filesys_reset();
                strncpy(mainMenu_whdload_game, folder, sizeof(mainMenu_whdload_game) - 1);
                mainMenu_whdload_game[sizeof(mainMenu_whdload_game) - 1] = '\0';
                whdload_ensure_game_dir(folder);
                whdload_mark_recent(folder);
                strncpy(uae4all_hard_dir, switch_whdload_game_root(mainMenu_whdload_game), 255);
                uae4all_hard_dir[255] = '\0';
                ApplyWHDLoadPreset(folder);
                switch_set_kickstart(kickstart, 0);
                switch_whdload_prepare_launch(folder);
                gui_update();
                mainMenu_case = MAIN_MENU_CASE_RESET;
                return;
            }
        }
    } else if (game->type == SWITCH_LIB_WHDLOAD) {
        switch_unmount_cd32();
        if (switch_whdload_can_launch(game->title)) {
            vita_eject_all_floppies();
            vita_eject_all_hdf();
            filesys_prepare_reset();
            filesys_reset();
            strncpy(mainMenu_whdload_game, game->title, sizeof(mainMenu_whdload_game) - 1);
            mainMenu_whdload_game[sizeof(mainMenu_whdload_game) - 1] = '\0';
            whdload_ensure_game_dir(game->title);
            whdload_mark_recent(game->title);
            strncpy(uae4all_hard_dir, switch_whdload_game_root(mainMenu_whdload_game), 255);
            uae4all_hard_dir[255] = '\0';
            ApplyWHDLoadPreset(game->title);
            switch_set_kickstart(kickstart, 0);
            switch_whdload_prepare_launch(game->title);
            gui_update();
            mainMenu_case = MAIN_MENU_CASE_RESET;
            return;
        } else {
            switch_show_message_box("WHDLoad Error", "No .slave file was found in the game directory.", "OK (A)");
        }
    } else if (game->type == SWITCH_LIB_CD32) {
        switch_reset_media_state();
        if (cdrom_open_image(game->path)) {
            mainMenu_whdload_game[0] = '\0';
            uae4all_hard_dir[0] = '\0';
            mainMenu_bootHD = 0;
            reset_hdConf();
            ApplyCd32Profile();
            switch_set_kickstart(kickstart, 0);
            if (!switch_kickstart_ready()) {
                cdrom_close_image();
                cdrom_set_cd32_mode(0);
                switch_show_kickstart_missing_box("CD32 Kickstart ROM required.", "Add kick40060.CD32 (512 KB) and kick40060.CD32.ext to ./kickstarts", 4);
                return;
            }
            {
                extern void switch_trace(const char *fmt, ...);
                switch_trace("lib_launch CD32 path='%s' ks=%d rom='%s' ext='%s' auto=%d",
                    game->path, kickstart, romfile, extfile, mainMenu_displayAuto);
            }
            bReloadKickstart = 1;
            gui_update();
            mainMenu_case = MAIN_MENU_CASE_RESET;
            return;
        } else {
            switch_show_message_box("CD32 Error", "The selected CD image could not be loaded.", "OK (A)");
        }
    } else if (game->type == SWITCH_LIB_HDF) {
        switch_reset_media_state();
        copy_drive_path(uae4all_hard_file0, game->path);
        make_hard_file_cfg_line(uae4all_hard_file0);
        mainMenu_whdload_game[0] = '\0';
        uae4all_hard_dir[0] = '\0';
        mainMenu_bootHD = 2;
        reset_hdConf();
        ApplyAutomaticGamePreset(1);
        switch_select_kickstart_with_fallback(kickstart);
        {
            extern void switch_trace(const char *fmt, ...);
            switch_trace("lib_launch HDF path='%s' ks=%d rom='%s' bootHD=%d auto=%d",
                game->path, kickstart, romfile, mainMenu_bootHD, mainMenu_displayAuto);
        }
        bReloadKickstart = 1;
        gui_update();
        mainMenu_case = MAIN_MENU_CASE_RESET;
        return;
    }
}

static void lib_open_options_flow(SwitchInputState *input, int *selected_item, const int *vis_index, int vis_count, int game_idx)
{
    lib_load_rom_dir();
    int opt = switch_show_library_options_dialog(s_lib_rom_dir);
    if (opt == 1) {
        char chosen_dir[512];
        chosen_dir[0] = '\0';
        int res = switch_gui_run_browser(chosen_dir, s_lib_rom_dir[0] ? s_lib_rom_dir : currentDir, 12);
        if (res == 1 && chosen_dir[0] != '\0') {
            strncpy(s_lib_rom_dir, chosen_dir, sizeof(s_lib_rom_dir) - 1);
            s_lib_rom_dir[sizeof(s_lib_rom_dir) - 1] = '\0';
            strncpy(currentDir, chosen_dir, 299);
            currentDir[299] = '\0';
            lib_save_rom_dir();
            saveAdfDir();
            char chg_msg[384];
            snprintf(chg_msg, sizeof(chg_msg), "ROM directory set to:\n%s\n\nRescanning library.", chosen_dir);
            switch_show_message_box("ROM Directory Updated", chg_msg, "OK (A)");
            lib_cover_unload();
            lib_rescan();
            *selected_item = 0;
            s_last_lib_selected_item = -1;
            s_lib_cached_has_cfg = 0;
            char msg[96];
            snprintf(msg, sizeof(msg), "ROM DIR UPDATED: %d GAMES", s_lib_game_count);
            switch_osd_show(msg, 2500);
        }
    } else if (opt == 2) {
        lib_cover_unload();
        lib_rescan();
        *selected_item = 0;
        s_last_lib_selected_item = -1;
        s_lib_cached_has_cfg = 0;
        char msg[96];
        snprintf(msg, sizeof(msg), "RESCAN COMPLETE: %d GAMES", s_lib_game_count);
        switch_osd_show(msg, 2500);
    } else if (opt == 3) {
        if (game_idx >= 0 && game_idx < vis_count) {
            SwitchLibGame *cur_g = &s_lib_games[vis_index[game_idx]];
            int rc = cover_mgr_download(cur_g->title);
            if (rc == 0) {
                lib_cover_unload();
                lib_cover_load(cur_g->title, cur_g->path);
                s_last_lib_selected_item = *selected_item;
                switch_show_message_box("Cover Downloaded", "Boxart saved to:\n./data/covers/", "OK (A)");
            } else if (rc == -6) {
                switch_show_message_box("Cover Not Found", "No boxart found on the server for this title.", "OK (A)");
            } else if (rc == -2) {
                switch_show_message_box("No Server Configured", "Configure server URL in:\n./data/covers/source.txt", "OK (A)");
            } else {
                switch_show_message_box("Download Failed", "Network error or no internet.\nServer: ./data/covers/source.txt", "OK (A)");
            }
        } else {
            switch_show_message_box("Download Cover", "Select a game from the list first.", "OK (A)");
        }
    } else if (opt == 4) {
        if (game_idx >= 0 && game_idx < vis_count) {
            SwitchLibGame *cur_g = &s_lib_games[vis_index[game_idx]];
            if (cover_mgr_use_latest_screenshot(cur_g->title)) {
                lib_cover_unload();
                lib_cover_load(cur_g->title, cur_g->path);
                s_last_lib_selected_item = *selected_item;
                switch_show_message_box("Boxart Updated", "Latest gameplay screenshot applied as Boxart!", "OK (A)");
            } else {
                switch_show_message_box("No Screenshot Found", "Take a screenshot during gameplay from Quick Menu or System Hub first.", "OK (A)");
            }
        } else {
            switch_show_message_box("Use Screenshot", "Select a game from the list first.", "OK (A)");
        }
    }
    while (1) {
        switch_gui_update_input(input);
        if (!(input->pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
            break;
        SDL_Delay(10);
    }
    input->pressed = 0;
    input->held = 0;
}

static const char *lib_short_tag(SwitchLibGameType type)
{
    switch (type) {
        case SWITCH_LIB_WHDLOAD: return "WHD";
        case SWITCH_LIB_LHA:     return "LHA";
        case SWITCH_LIB_FLOPPY:  return "ADF";
        case SWITCH_LIB_M3U:     return "M3U";
        case SWITCH_LIB_ZIP:     return "ZIP";
        case SWITCH_LIB_CD32:    return "CD32";
        case SWITCH_LIB_HDF:     return "HDF";
        default:                 return "GAME";
    }
}

void switch_view_library_vision(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    if (!s_lib_scanned || s_lib_refresh_requested) {
        s_lib_refresh_requested = 0;
        lib_rescan();
        s_last_lib_selected_item = -1;
    }

    whdload_refresh_meta();

    static int vis_index[4096];
    int vis_count = 0;
    for (int k = 0; k < s_lib_game_count; k++) {
        bool keep = false;
        if (s_lib_filter == 0) keep = true;
        else if (s_lib_filter == 1) keep = (s_lib_games[k].type == SWITCH_LIB_FLOPPY);
        else if (s_lib_filter == 2) keep = (s_lib_games[k].type == SWITCH_LIB_ZIP);
        else if (s_lib_filter == 3) keep = (s_lib_games[k].type == SWITCH_LIB_M3U);
        else if (s_lib_filter == 4) keep = (s_lib_games[k].type == SWITCH_LIB_WHDLOAD);
        else if (s_lib_filter == 5) keep = (s_lib_games[k].type == SWITCH_LIB_LHA);
        else if (s_lib_filter == 6) keep = (s_lib_games[k].type == SWITCH_LIB_CD32);
        else if (s_lib_filter == 7) keep = (s_lib_games[k].type == SWITCH_LIB_HDF);
        else if (s_lib_filter == 8) keep = whdload_is_favorite(s_lib_games[k].title);
        if (keep && !lib_title_matches(s_lib_games[k].title, s_lib_search))
            keep = false;
        if (keep)
            vis_index[vis_count++] = k;
    }

    const int head_rows = 3;
    const int total_rows = head_rows + vis_count;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_LIBRARY, input, selected_item, total_rows, 0, &activate, &lr_dir, &back_btn);

    int game_idx = *selected_item - head_rows;

    if (input->pressed & SWITCH_BTN_MINUS) {
        switch_gui_set_screen(SWITCH_SCREEN_SYSTEM_HUB);
        return;
    }

    if (vis_count > 0 && lr_dir != 0 && game_idx >= 0 && game_idx < vis_count) {
        int next_g = lib_find_next_letter_index(vis_index, vis_count, game_idx, lr_dir);
        *selected_item = head_rows + next_g;
        game_idx = next_g;
        switch_sync_list_scroll(SWITCH_SCREEN_LIBRARY, *selected_item, total_rows);
    }

    if (input->pressed & (SWITCH_BTN_L | SWITCH_BTN_R)) {
        if (game_idx >= 0 && game_idx < vis_count) {
            SwitchLibGame *cur_g = &s_lib_games[vis_index[game_idx]];
            if (cur_g->type == SWITCH_LIB_FLOPPY || cur_g->type == SWITCH_LIB_M3U || cur_g->type == SWITCH_LIB_ZIP) {
                int mdir = (input->pressed & SWITCH_BTN_R) ? 1 : 2;
                cur_g->model = (cur_g->model + mdir) % 3;
                lib_save_model_to_cache(cur_g, cur_g->model);
                const char *mname = (cur_g->model == 2) ? "AMIGA 1200 (AGA)" : ((cur_g->model == 1) ? "AMIGA 600 (ECS)" : "AMIGA 500 (OCS 1.3)");
                char mmsg[96];
                snprintf(mmsg, sizeof(mmsg), "PROFILE: %s", mname);
                switch_osd_show(mmsg, 1800);
            } else if (vis_count > 0) {
                int ldir = (input->pressed & SWITCH_BTN_R) ? 1 : -1;
                int next_g = lib_find_next_letter_index(vis_index, vis_count, game_idx, ldir);
                *selected_item = head_rows + next_g;
                game_idx = next_g;
                switch_sync_list_scroll(SWITCH_SCREEN_LIBRARY, *selected_item, total_rows);
            }
        }
    }

    if (*selected_item == 1) {
        if (input->pressed & SWITCH_BTN_LEFT)
            s_lib_chip = (s_lib_chip + LIB_CHIP_COUNT - 1) % LIB_CHIP_COUNT;
        if (input->pressed & SWITCH_BTN_RIGHT)
            s_lib_chip = (s_lib_chip + 1) % LIB_CHIP_COUNT;
    }

    if (input->pressed & SWITCH_BTN_X) {
        s_lib_filter = (s_lib_filter + 1) % 9;
        s_lib_chip = lib_filter_to_chip(s_lib_filter);
        *selected_item = (s_lib_game_count > 0) ? head_rows : 0;
        s_last_lib_selected_item = -1;
        s_lib_cached_has_cfg = 0;
        switch_sync_list_scroll(SWITCH_SCREEN_LIBRARY, *selected_item, total_rows);
        const char *fnames[9] = {
            "ALL GAMES", "FLOPPY (ADF)", "ZIP ARCHIVES", "M3U PLAYLISTS",
            "WHDLOAD INSTALLED", "LHA ARCHIVES", "CD32 IMAGES",
            "HARDFILES (HDF)", "FAVORITES"
        };
        char f_msg[64];
        snprintf(f_msg, sizeof(f_msg), "FILTER: %s", fnames[s_lib_filter]);
        switch_osd_show(f_msg, 1500);
        return;
    }

    if (input->pressed & SWITCH_BTN_ZR) {
        char *res = kbdswitch_get_str((char *)"Search games", s_lib_search, sizeof(s_lib_search) - 1, 0);
        if (res) {
            strncpy(s_lib_search, res, sizeof(s_lib_search) - 1);
            s_lib_search[sizeof(s_lib_search) - 1] = '\0';
        }
        *selected_item = (s_lib_game_count > 0) ? head_rows : 0;
        s_last_lib_selected_item = -1;
        s_lib_cached_has_cfg = 0;
        switch_sync_list_scroll(SWITCH_SCREEN_LIBRARY, *selected_item, total_rows);
        char s_msg[96];
        if (s_lib_search[0])
            snprintf(s_msg, sizeof(s_msg), "SEARCH: %s", s_lib_search);
        else
            snprintf(s_msg, sizeof(s_msg), "SEARCH CLEARED");
        switch_osd_show(s_msg, 1800);
        return;
    }

    if ((input->pressed & SWITCH_BTN_ZL) && game_idx >= 0 && game_idx < vis_count) {
        SwitchLibGame *cur_g = &s_lib_games[vis_index[game_idx]];
        whdload_toggle_favorite(cur_g->title);
        bool now_fav = whdload_is_favorite(cur_g->title);
        char fav_msg[128];
        snprintf(fav_msg, sizeof(fav_msg), "%s: %s", now_fav ? "ADDED TO FAVORITES" : "REMOVED FROM FAVORITES", cur_g->title);
        switch_osd_show(fav_msg, 2000);
    }

    if (input->pressed & SWITCH_BTN_Y) {
        lib_open_options_flow(input, selected_item, vis_index, vis_count, game_idx);
        return;
    }

    if (activate) {
        if (*selected_item == 0) {
            switch_gui_set_screen(SWITCH_SCREEN_SYSTEM_HUB);
            return;
        } else if (*selected_item == 1) {
            lib_apply_filter_chip(s_lib_chip);
            s_last_lib_selected_item = -1;
            switch_sync_list_scroll(SWITCH_SCREEN_LIBRARY, *selected_item, total_rows);
            return;
        } else if (*selected_item == 2) {
            lib_open_options_flow(input, selected_item, vis_index, vis_count, game_idx);
            return;
        } else if (game_idx >= 0 && game_idx < vis_count) {
            lib_launch_game(input, &s_lib_games[vis_index[game_idx]]);
            return;
        }
    }

    if (game_idx >= 0 && game_idx < vis_count) {
        if (*selected_item != s_last_lib_selected_item) {
            s_last_lib_selected_item = *selected_item;
            s_lib_cover_pending = *selected_item;
            s_lib_cover_wait = 4;
        } else if (s_lib_cover_pending == *selected_item) {
            if (s_lib_cover_wait > 0) {
                s_lib_cover_wait--;
            } else {
                const SwitchLibGame *cur_g = &s_lib_games[vis_index[game_idx]];
                lib_cover_load(cur_g->title, cur_g->path);
                s_lib_cached_has_cfg = lib_entry_has_config(cur_g);
                s_lib_cover_pending = -1;
            }
        }
    } else if (s_last_lib_selected_item != *selected_item) {
        s_last_lib_selected_item = *selected_item;
        s_lib_cached_has_cfg = 0;
        s_lib_cover_pending = -1;
        lib_cover_unload();
    }

    char sec_label[96];
    if (s_lib_search[0])
        snprintf(sec_label, sizeof(sec_label), "SEARCH: %s", s_lib_search);
    else
        snprintf(sec_label, sizeof(sec_label), "INFO");
    switch_draw_vision_frame(sec_label);

    int scr = s_scroll_offset[SWITCH_SCREEN_LIBRARY];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int r = scr + slot;
        if (r >= total_rows) break;
        if (r == 0) {
            switch_draw_vision_row(slot, "< System Hub >", "HUB", *selected_item == 0, true, false);
        } else if (r == 1) {
            lib_draw_filter_bar(SWITCH_VISION_LIST_PAD_X - 2.0f,
                                SWITCH_VISION_LIST_PAD_Y + (SWITCH_VISION_ROW_H + SWITCH_VISION_ROW_GAP),
                                SWITCH_VISION_ITEM_W, SWITCH_VISION_ROW_H, *selected_item == 1);
        } else if (r == 2) {
            switch_draw_vision_row(slot, "[ Library & Cover Options ]", "OPT", *selected_item == 2, true, false);
        } else {
            int gi = r - head_rows;
            const SwitchLibGame *g = &s_lib_games[vis_index[gi]];
            bool fav = whdload_is_favorite(g->title);
            switch_draw_vision_row(slot, g->title, lib_short_tag(g->type), *selected_item == r, false, fav);
        }
    }
    switch_draw_vision_scrollbar(*selected_item, total_rows, SWITCH_VISION_ROWS);

    static const char *filter_short[9] = { "ALL", "ADF", "ZIP", "M3U", "WHD", "LHA", "CD32", "HDF", "FAV" };
    char mid_b[24];
    if (game_idx >= 0 && game_idx < vis_count)
        snprintf(mid_b, sizeof(mid_b), "%03d/%03d", game_idx + 1, vis_count);
    else
        snprintf(mid_b, sizeof(mid_b), "%d ROMS", vis_count);

    const SwitchLibGame *sel_g = (game_idx >= 0 && game_idx < vis_count) ? &s_lib_games[vis_index[game_idx]] : NULL;
    const char *top_badge = sel_g ? lib_short_tag(sel_g->type) : "NEXUS";
    switch_draw_vision_side_panel(sysinfo, top_badge, mid_b, filter_short[s_lib_filter], NULL, sel_g == NULL);

    switch_draw_rounded_rect(SWITCH_PREVIEW_X, SWITCH_PREVIEW_Y, SWITCH_PREVIEW_W, SWITCH_PREVIEW_H, 2.0f, RGBA8(6, 13, 24, 255));
    switch_draw_rounded_rect_outline(SWITCH_PREVIEW_X, SWITCH_PREVIEW_Y, SWITCH_PREVIEW_W, SWITCH_PREVIEW_H, 2.0f, 1.0f, SWITCH_COLOR_CYAN_DIM);

    if (sel_g) {
        if (s_vision_scaled_cover) {
            int dx = (int)(SWITCH_PREVIEW_X + (SWITCH_PREVIEW_W - s_vision_scaled_cover->w) * 0.5f);
            int dy = (int)(SWITCH_PREVIEW_Y + (SWITCH_PREVIEW_H - s_vision_scaled_cover->h) * 0.5f);
            SDL_Rect dst_r = { (Sint16)dx, (Sint16)dy, (Uint16)s_vision_scaled_cover->w, (Uint16)s_vision_scaled_cover->h };
            SDL_BlitSurface(s_vision_scaled_cover, NULL, prSDLScreen, &dst_r);
        } else {
            s_lib_cover_angle += 0.08f;
            if (s_lib_cover_angle >= 360.0f) s_lib_cover_angle -= 360.0f;
            switch_draw_boing_ball_icon(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 98.0f, 38.0f, s_lib_cover_angle);
            switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 156.0f, SWITCH_COLOR_TEXT_WHITE, 0.96f, "NO BOXART FOUND");
            switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 186.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.78f, "Press (Y) to Download Cover or Use Screenshot");
            switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 210.0f, SWITCH_COLOR_TEXT_MUTED, 0.72f, "During play: Quick Menu -> Save Screen as Boxart");
        }

        char lib_meta_key[256];
        cover_mgr_normalize(sel_g->title, lib_meta_key, sizeof(lib_meta_key));
        struct GameMetadata lib_gm;
        bool has_meta = meta_db_lookup(lib_meta_key, &lib_gm);

        const char *prof_label = "A500 (OCS 1.3 | 512K+512K)";
        if (sel_g->type == SWITCH_LIB_WHDLOAD) {
            int is_aga = 1;
            prof_label = is_aga ? "WHDLoad A1200 AGA | 68020 + 4MB Fast" : "WHDLoad A500 OCS | 68000 + 4MB Fast";
        } else if (sel_g->type == SWITCH_LIB_CD32) {
            prof_label = "Amiga CD32 Akiko | KS 3.1 Extended";
        } else if (sel_g->type == SWITCH_LIB_HDF) {
            prof_label = "A1200 Bootable Hardfile (.hdf)";
        } else if (sel_g->type == SWITCH_LIB_LHA) {
            prof_label = "Auto-Unpack LHA -> WHDLoad Dir";
        } else if (sel_g->model == 2) {
            prof_label = "A1200 (AGA 3.1 | 68020 2MB+4MB)";
        } else if (sel_g->model == 1) {
            prof_label = "A600 (ECS 2.05 | 68000 2MB Chip)";
        }

        char yr_genre[128];
        if (has_meta && strcmp(lib_gm.year, "N/A") != 0)
            snprintf(yr_genre, sizeof(yr_genre), "%s  |  %s", lib_gm.year, lib_gm.genre);
        else
            snprintf(yr_genre, sizeof(yr_genre), "%s  |  Commodore Amiga", lib_short_tag(sel_g->type));

        char dev_buf[128];
        if (has_meta && strcmp(lib_gm.developer, "N/A") != 0)
            snprintf(dev_buf, sizeof(dev_buf), "%s  (Players: %s)", lib_gm.developer, lib_gm.players);
        else
            snprintf(dev_buf, sizeof(dev_buf), "Unknown / Community Archive");

        switch_draw_vision_info_line(SWITCH_INFO_Y + 6.0f,  "Title:", sel_g->title, SWITCH_COLOR_TEXT_WHITE);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 30.0f, "Developer:", dev_buf, SWITCH_COLOR_TEXT_MUTED);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 54.0f, "Released:", yr_genre, SWITCH_COLOR_AMIGA_ORANGE);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 78.0f, "Hardware:", prof_label, SWITCH_COLOR_CYAN_BRIGHT);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 102.0f,"Config:", s_lib_cached_has_cfg ? "Custom .conf Ready (./conf/)" : "Auto Profile (L/R changes A500/A600/A1200)",
                                     s_lib_cached_has_cfg ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_TEXT_DIM);

        float hx = SWITCH_INFO_X + 4.0f;
        float hy = SWITCH_INFO_Y + 156.0f;
        switch_draw_hint_item(hx, hy, SWITCH_GLYPH_A, "Launch");
        hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_A, "Launch") + 10.0f;
        switch_draw_hint_item(hx, hy, SWITCH_GLYPH_Y, "Covers");
        hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_Y, "Covers") + 10.0f;
        switch_draw_hint_item(hx, hy, SWITCH_GLYPH_X, "Filter");
        hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_X, "Filter") + 10.0f;
        switch_draw_hint_item(hx, hy, SWITCH_GLYPH_MINUS, "Hub");
        hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_MINUS, "Hub") + 10.0f;
        switch_draw_hint_item(hx, hy, SWITCH_GLYPH_ZL, "Fav");
        hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_ZL, "Fav") + 10.0f;
        switch_draw_hint_item(hx, hy, SWITCH_GLYPH_ZR, "Search");
    } else {
        s_lib_cover_angle += 0.08f;
        if (s_lib_cover_angle >= 360.0f) s_lib_cover_angle -= 360.0f;
        switch_draw_boing_ball_icon(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 102.0f, 44.0f, s_lib_cover_angle);
        switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 170.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.15f, "AMIGANEXUS // SWITCH");
        switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 202.0f, SWITCH_COLOR_TEXT_WHITE, 0.85f, "Amiga Vision Cyber Launcher");

        const char *empty_sel = "Board Ready";
        if (*selected_item == 0) empty_sel = "System Hub";
        else if (*selected_item == 1) empty_sel = "Filters & Sort";
        else if (*selected_item == 2) empty_sel = "Library & Cover Options";
        switch_draw_vision_info_line(SWITCH_INFO_Y + 6.0f,  "Selection:", empty_sel, SWITCH_COLOR_TEXT_WHITE);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 30.0f, "Kickstart:", switch_kickstart_ready() ? get_filename_only(romfile) : "Missing ROM (Check ./kickstarts/)",
                                     switch_kickstart_ready() ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_DANGER);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 54.0f, "Library:", s_lib_search[0] ? s_lib_search : (vis_count > 0 ? "WHDLoad / ADF / HDF / CD32 Ready" : "No games found in ./roms/"),
                                     s_lib_search[0] ? SWITCH_COLOR_AMIGA_ORANGE : SWITCH_COLOR_CYAN_BRIGHT);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 78.0f, "Display:", mainMenu_displayAuto ? "Auto Screen (Hardware DIW)" : presetMode, SWITCH_COLOR_AMIGA_ORANGE);
        switch_draw_info_hints_3(SWITCH_GLYPH_A, (*selected_item == 0) ? "Enter Hub" : ((*selected_item == 1) ? "Apply Filter" : "Options"), SWITCH_GLYPH_X, "Filter", SWITCH_GLYPH_PLUS, "Boot / Resume");
    }
}

void switch_view_library(SwitchInputState *input, int *selected_item)
{
    SwitchSystemInfo dummy;
    memset(&dummy, 0, sizeof(dummy));
    switch_gui_update_system_info(&dummy);
    switch_view_library_vision(input, selected_item, &dummy);
}

static void switch_mount_hdf_slot(int idx, const char *new_file)
{
    char *hdf_files[4] = { uae4all_hard_file0, uae4all_hard_file1, uae4all_hard_file2, uae4all_hard_file3 };
    if (idx < 0 || idx > 3) idx = 0;
    cdrom_close_image();
    cdrom_set_cd32_mode(0);
    copy_drive_path(hdf_files[idx], new_file);
    make_hard_file_cfg_line(hdf_files[idx]);
    mainMenu_whdload_game[0] = '\0';
    uae4all_hard_dir[0] = '\0';
    mainMenu_bootHD = 2;
    reset_hdConf();
    ApplyAutomaticGamePreset(1);
    switch_select_kickstart_with_fallback(kickstart);
    bReloadKickstart = 1;
    s_hdf_mgr_analyzed = -1;
    gui_update();
}

void switch_view_media(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 8;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_MEDIA, input, selected_item, total_items, 4, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_SYSTEM_HUB);
        return;
    }

    if (lr_dir != 0 && *selected_item == 1 && g_m3u.is_active) {
        if (lr_dir < 0) m3u_prev_disk();
        else m3u_next_disk();
    }

    if (activate) {
        if (*selected_item == 1) {
            if (g_m3u.is_active) {
                m3u_next_disk();
            } else {
                char new_file[512];
                new_file[0] = '\0';
                int res = switch_gui_run_browser(new_file, currentDir[0] ? currentDir : "./roms", 0);
                input->pressed = 0;
                if (res == 1 && new_file[0] != '\0') {
                    bool reset_cfg = (!emulating || cdrom_is_cd32_mode() != 0 || mainMenu_bootHD != 0);
                    switch_unmount_cd32();
                    if (mainMenu_drives < 1) mainMenu_drives = 1;
                    const char *dot = strrchr(new_file, '.');
                    if (dot && strcasecmp(dot, ".m3u") == 0) m3u_load(new_file);
                    else { m3u_clear(); copy_drive_path(uae4all_image_file0, new_file); }
                    mainMenu_whdload_game[0] = '\0';
                    uae4all_hard_dir[0] = '\0';
                    mainMenu_bootHD = 0;
                    reset_hdConf();
                    if (reset_cfg) {
                        ApplyAutomaticGamePreset(0);
                        switch_select_kickstart_with_fallback(kickstart);
                        bReloadKickstart = 1;
                    }
                    gui_update();
                }
            }
        } else if (*selected_item == 2 || *selected_item == 3) {
            int drv = (*selected_item == 2) ? 0 : 1;
            char *drive_files[2] = { uae4all_image_file0, uae4all_image_file1 };
            char new_file[512];
            new_file[0] = '\0';
            int res = switch_gui_run_browser(new_file, currentDir[0] ? currentDir : "./roms", drv);
            input->pressed = 0;
            if (res == 1 && new_file[0] != '\0') {
                bool reset_cfg = (!emulating || cdrom_is_cd32_mode() != 0 || (drv == 0 && mainMenu_bootHD != 0));
                switch_unmount_cd32();
                if (mainMenu_drives < drv + 1) mainMenu_drives = drv + 1;
                if (drv == 0) {
                    const char *dot = strrchr(new_file, '.');
                    if (dot && strcasecmp(dot, ".m3u") == 0) m3u_load(new_file);
                    else { m3u_clear(); copy_drive_path(uae4all_image_file0, new_file); }
                    mainMenu_whdload_game[0] = '\0';
                    uae4all_hard_dir[0] = '\0';
                    mainMenu_bootHD = 0;
                    reset_hdConf();
                } else {
                    copy_drive_path(drive_files[1], new_file);
                }
                if (reset_cfg && drv == 0) {
                    ApplyAutomaticGamePreset(0);
                    switch_select_kickstart_with_fallback(kickstart);
                    bReloadKickstart = 1;
                }
                gui_update();
            } else if (res == 2) {
                if (drv == 0) m3u_clear();
                drive_files[drv][0] = '\0';
                gui_update();
            }
        } else if (*selected_item == 4) {
            char new_file[512];
            new_file[0] = '\0';
            int res = switch_gui_run_browser(new_file, currentDir[0] ? currentDir : "./roms", 8);
            input->pressed = 0;
            if (res == 1 && new_file[0] != '\0') {
                switch_reset_media_state();
                if (cdrom_open_image(new_file)) {
                    mainMenu_whdload_game[0] = '\0';
                    ApplyCd32Profile();
                    switch_set_kickstart(kickstart, 0);
                    bReloadKickstart = 1;
                    gui_update();
                    switch_show_message_box("CD32 Disc", "CD32 disc loaded and ready to play.", "OK (A)");
                } else {
                    switch_show_message_box("CD32 Error", "Could not open the selected CD image.", "OK (A)");
                }
            }
        } else if (*selected_item == 5) {
            s_whd_parent_screen = SWITCH_SCREEN_MEDIA;
            switch_gui_set_screen(SWITCH_SCREEN_WHDLOAD);
            return;
        } else if (*selected_item == 6) {
            char new_file[512];
            new_file[0] = '\0';
            int res = switch_gui_run_browser(new_file, currentDir[0] ? currentDir : "./roms", 4);
            input->pressed = 0;
            if (res == 1 && new_file[0] != '\0') {
                switch_mount_hdf_slot(0, new_file);
                switch_show_message_box("Hard Drive Mounted", "Hardfile mounted with A1200 profile.", "OK (A)");
            } else if (res == 2) {
                uae4all_hard_file0[0] = '\0';
                if (!uae4all_hard_file1[0] && !uae4all_hard_file2[0] && !uae4all_hard_file3[0])
                    mainMenu_bootHD = 0;
                reset_hdConf();
                bReloadKickstart = 1;
                gui_update();
            }
        } else if (*selected_item == 7) {
            switch_reset_media_state();
            bReloadKickstart = 1;
            gui_update();
            switch_show_message_box("Media Ejected", "All floppy disks, CDs and hard drives ejected.", "OK (A)");
        }
    }

    if (input->pressed & SWITCH_BTN_Y) {
        if (*selected_item == 2) {
            m3u_clear();
            uae4all_image_file0[0] = '\0';
            gui_update();
        } else if (*selected_item == 3) {
            uae4all_image_file1[0] = '\0';
            gui_update();
        } else if (*selected_item == 4) {
            cdrom_close_image();
            cdrom_set_cd32_mode(0);
            bReloadKickstart = 1;
        } else if (*selected_item == 6) {
            uae4all_hard_file0[0] = '\0';
            mainMenu_bootHD = 0;
            reset_hdConf();
            bReloadKickstart = 1;
            gui_update();
        }
    }

    char m_next[64], m_df0[64], m_df1[64], m_cd[64], m_hdf[64];
    if (g_m3u.is_active)
        snprintf(m_next, sizeof(m_next), "Next Disk (%d/%d M3U)", g_m3u.current_disk + 1, g_m3u.disk_count);
    else
        snprintf(m_next, sizeof(m_next), "Next Disk (Load M3U / Floppy)");
    snprintf(m_df0, sizeof(m_df0), "Floppy 1 (DF0:): %s", uae4all_image_file0[0] ? get_filename_only(uae4all_image_file0) : "Empty");
    snprintf(m_df1, sizeof(m_df1), "Floppy 2 (DF1:): %s", uae4all_image_file1[0] ? get_filename_only(uae4all_image_file1) : "Empty");
    snprintf(m_cd,  sizeof(m_cd),  "CD32 Disc: %s", current_cd_image[0] ? get_filename_only(current_cd_image) : "None");
    snprintf(m_hdf, sizeof(m_hdf), "Hard Drive (HDF): %s", uae4all_hard_file0[0] ? get_filename_only(uae4all_hard_file0) : "None");

    const char *titles[8] = {
        "< Back",
        m_next,
        m_df0,
        m_df1,
        m_cd,
        "Play WHDLoad Game...",
        m_hdf,
        "Eject All Disks & Drives"
    };
    const char *tags[8] = {
        "BACK",
        g_m3u.is_active ? "M3U" : "--",
        uae4all_image_file0[0] ? "ADF" : "EMPTY",
        uae4all_image_file1[0] ? "ADF" : "EMPTY",
        cdrom_is_inserted ? "CD32" : "EMPTY",
        "WHD",
        uae4all_hard_file0[0] ? "HDF" : "EMPTY",
        "EJECT"
    };
    const char *descs[8] = {
        "Return to main menu",
        g_m3u.is_active ? "Switch to next disc in multi-disk game (Left/Right)" : "Load multi-disk M3U playlist or ADF image",
        "Insert floppy disk into drive 1 (Y: Eject)",
        "Insert optional second floppy disk into drive 2 (Y: Eject)",
        "Pick CD32 ISO, CUE or CHD disc image (Y: Eject)",
        "Browse installed WHDLoad hard-drive games",
        "Mount an Amiga HDF hard drive image (Y: Eject)",
        "Remove all currently loaded disks, CDs and hard drives"
    };

    switch_draw_vision_frame("MEDIA");
    int scr = s_scroll_offset[SWITCH_SCREEN_MEDIA];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, titles[i], tags[i], *selected_item == i, i == 0 || i == 5, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "MEDIA", cdrom_is_inserted ? "CD32" : (uae4all_hard_file0[0] ? "HDF" : (uae4all_image_file0[0] ? "ADF" : "IDLE")),
        emulating ? "LIVE" : "READY", NULL, false);

    switch_draw_preview_panel_box("CURRENTLY LOADED MEDIA");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 48.0f;
    switch_draw_led(px,          py, "DF0",  uae4all_image_file0[0] != '\0', SWITCH_COLOR_AMIGA_GREEN);
    switch_draw_led(px + 80.0f,  py, "DF1",  uae4all_image_file1[0] != '\0', SWITCH_COLOR_AMIGA_GREEN);
    switch_draw_led(px + 160.0f, py, "HDF",  uae4all_hard_file0[0] != '\0', SWITCH_COLOR_AMIGA_ORANGE);
    switch_draw_led(px + 240.0f, py, "CD32", cdrom_is_inserted != 0, SWITCH_COLOR_CYAN_BRIGHT);
    py += 36.0f;
    switch_draw_text(px, py, SWITCH_COLOR_TEXT_WHITE, 0.82f, m_df0);
    py += 24.0f;
    switch_draw_text(px, py, SWITCH_COLOR_TEXT_MUTED, 0.80f, m_df1);
    py += 24.0f;
    switch_draw_text(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.80f, m_hdf);
    py += 24.0f;
    switch_draw_text(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.80f, m_cd);

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f, "Option:", titles[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Info:", descs[*selected_item], SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Select / Change", SWITCH_GLYPH_Y, "Eject", SWITCH_GLYPH_PLUS, "Play Now");
}

void switch_view_advanced(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    static const struct {
        const char *title;
        const char *tag;
        const char *desc;
        bool is_dir;
    } adv_items[12] = {
        { "< Back",                        "BACK",  "Return to simplified main menu", true },
        { "Floppy Drives (DF0-DF3)",       "DISK",  "All 4 floppy slots, turbo speed & read-only locks", true },
        { "Hard Disks & Workbench",        "HDF",   "Configure 4 HDF slots and HD boot mode", true },
        { "HDF Inspector & Backup",        "MGR",   "Analyze partitions/RDB, toggle R/O & backup", true },
        { "Create Blank HDF",              "NEW",   "Create blank 32MB-2048MB .hdf disk images", true },
        { "WHDLoad Games & LHA",           "WHD",   "Launch WHDLoad folders or install .LHA archives", true },
        { "CD32 Console & Options",        "CD32",  "CD32 Akiko options, pad remap & disc info", true },
        { "Hardware (Kickstart / CPU)",    "HW",    "Manual Kickstart ROM, 68k CPU, RAM & RTG VRAM", true },
        { "Configs & System Tools",        "CONF",  "Load/save ./conf/ profiles, auto-scan & defaults", true },
        { "FTP Wireless Transfer",         "FTP",   "Send ROMs and covers from PC over Wi-Fi", true },
        { "Save Screen as Boxart",         "SHOT",  "Use current paused game frame as Library cover", false },
        { "About AmigaNexus",              "ABOUT", "Version, credits and original UAE4ALL authors", false }
    };

    const int total_items = 12;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_ADVANCED, input, selected_item, total_items, 8, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_SYSTEM_HUB);
        return;
    }

    if (activate) {
        switch (*selected_item) {
        case 1:  switch_gui_set_screen(SWITCH_SCREEN_FLOPPY); return;
        case 2:  switch_gui_set_screen(SWITCH_SCREEN_HARD_DISK); return;
        case 3:  s_hdf_parent_screen = SWITCH_SCREEN_ADVANCED; switch_gui_set_screen(SWITCH_SCREEN_HDF_MANAGER); return;
        case 4:  s_hdf_mgr_slot = 0; s_hdf_parent_screen = SWITCH_SCREEN_ADVANCED; switch_gui_set_screen(SWITCH_SCREEN_HDF_CREATE); return;
        case 5:  s_whd_parent_screen = SWITCH_SCREEN_ADVANCED; switch_gui_set_screen(SWITCH_SCREEN_WHDLOAD); return;
        case 6:  switch_gui_set_screen(SWITCH_SCREEN_CD32); return;
        case 7:  switch_gui_set_screen(SWITCH_SCREEN_HARDWARE); return;
        case 8:  switch_gui_set_screen(SWITCH_SCREEN_SYSTEM); return;
        case 9:
            if (switch_ftp_start() == 0) {
                s_ftp_parent_screen = SWITCH_SCREEN_ADVANCED;
                s_ftp_modal_active = true;
                s_ftp_modal_frames = 0;
                switch_gui_set_screen(SWITCH_SCREEN_FTP);
            } else {
                switch_show_message_box("FTP Error", "Unable to start FTP server. Check Wi-Fi connection.", "OK (A)");
            }
            return;
        case 10:
            if (emulating) {
                vita_cover_shot_request = 1;
                mainMenu_case = MAIN_MENU_CASE_RUN;
                return;
            } else {
                switch_show_message_box("Boxart Shot", "Launch a game before capturing its screen as Boxart.", "OK (A)");
            }
            break;
        case 11: switch_show_about_box(); break;
        }
    }

    switch_draw_vision_frame("ADVANCED");
    int scr = s_scroll_offset[SWITCH_SCREEN_ADVANCED];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, adv_items[i].title, adv_items[i].tag, *selected_item == i, adv_items[i].is_dir, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "PRO", "TOOLS", emulating ? "LIVE" : "IDLE", NULL, false);

    switch_draw_preview_panel_box("POWER USER CONFIGURATION");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 48.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.85f, "CPU: %s  |  Chipset: %s  |  BootHD: %d",
        mainMenu_CPU_model ? "68020" : "68000",
        (mainMenu_chipset & 3) == 2 ? "AGA" : ((mainMenu_chipset & 3) == 1 ? "ECS" : "OCS"),
        mainMenu_bootHD);
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.82f, "ROM: %s (%s)",
        kickstarts_rom_names[kickstart % KICKSTART_ROM_COUNT],
        switch_kickstart_ready() ? "LOADED" : "MISSING");
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.80f, "RAM: Chip %d | Fast %d | Drives %d | Sound %s",
        mainMenu_chipMemory, mainMenu_fastMemory, mainMenu_drives, mainMenu_sound ? "ON" : "MUTE");

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Tool:", adv_items[*selected_item].title, SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Detail:", adv_items[*selected_item].desc, SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Open", SWITCH_GLYPH_B, "Back", SWITCH_GLYPH_PLUS, "Boot Amiga");
}

void switch_view_system_hub(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    static const struct {
        const char *title;
        const char *tag;
        const char *desc;
        bool is_dir;
    } hub_items[10] = {
        { "< Back to Games",            "BACK",  "Return to the visual game browser", true },
        { "Play / Resume Game",         "RUN",   "Start the selected game or continue playing", true },
        { "Save & Load Game",           "SAVE",  "Save or load your game progress (10 slots)", true },
        { "Change Disk / Media",        "DISK",  "Swap floppy disks, load CD32 disc or hard drive", true },
        { "Amiga Model (Easy Presets)", "MODEL", "Pick A500, A1200 or CD32 in one click", true },
        { "Screen & Picture",           "VIDEO", "Auto Fit screen, CRT filter & TV region", true },
        { "Controllers & Sound",        "INPUT", "Joy-Con 2P mode, player port & floppy sound", true },
        { "Restart Current Game",       "RST",   "Reset the Amiga cleanly with current setup", false },
        { "Advanced Settings...",       "PRO",   "Extra drives, HDF tools, CPU/RAM, configs, FTP", true },
        { "Quit App",                   "EXIT",  "Close AmigaNexus cleanly", false }
    };

    const int total_items = 10;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_SYSTEM_HUB, input, selected_item, total_items, 8, &activate, &lr_dir, &back_btn);

    if (back_btn || (input->pressed & SWITCH_BTN_MINUS) || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_LIBRARY);
        return;
    }

    if (activate) {
        switch (*selected_item) {
        case 1:  switch_start_action(); return;
        case 2:  switch_gui_set_screen(SWITCH_SCREEN_SAVESTATES); return;
        case 3:  switch_gui_set_screen(SWITCH_SCREEN_MEDIA); return;
        case 4:  switch_gui_set_screen(SWITCH_SCREEN_PRESETS); return;
        case 5:  switch_gui_set_screen(SWITCH_SCREEN_DISPLAY); return;
        case 6:  switch_gui_set_screen(SWITCH_SCREEN_CONTROLS); return;
        case 7:
            if (!emulating) {
                if (switch_start_action())
                    mainMenu_case = MAIN_MENU_CASE_RESET;
            } else {
                mainMenu_case = MAIN_MENU_CASE_RESET;
            }
            return;
        case 8:  switch_gui_set_screen(SWITCH_SCREEN_ADVANCED); return;
        case 9:
            if (switch_show_confirm_box("Quit AmigaNexus", "Close AmigaNexus and return to Nintendo Switch?", "Quit", "Cancel"))
                mainMenu_case = MAIN_MENU_CASE_QUIT;
            return;
        }
    }

    switch_draw_vision_frame("MENU");
    int scr = s_scroll_offset[SWITCH_SCREEN_SYSTEM_HUB];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, hub_items[i].title, hub_items[i].tag, *selected_item == i, hub_items[i].is_dir, i == 1);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);

    char mid_b[24];
    snprintf(mid_b, sizeof(mid_b), "%02d/%02d", *selected_item + 1, total_items);
    switch_draw_vision_side_panel(sysinfo, "MENU", mid_b, emulating ? "LIVE" : "IDLE", NULL, true);

    switch_draw_preview_panel_box("AMIGA STATUS");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 46.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.85f, "Model: %s (%s)  |  Audio: %s",
        mainMenu_CPU_model ? "A1200 / CD32" : "A500 / ECS",
        (mainMenu_chipset & 3) == 2 ? "AGA" : ((mainMenu_chipset & 3) == 1 ? "ECS" : "OCS"),
        mainMenu_sound ? "ON" : "MUTE");
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.82f, "Kickstart: %s (%s)",
        kickstarts_rom_names[kickstart % KICKSTART_ROM_COUNT],
        switch_kickstart_ready() ? "READY" : "MISSING");
    py += 30.0f;

    switch_draw_led(px,          py, "PWR",  true, SWITCH_COLOR_AMIGA_RED);
    switch_draw_led(px + 68.0f,  py, "DF0",  uae4all_image_file0[0] != '\0', SWITCH_COLOR_AMIGA_GREEN);
    switch_draw_led(px + 136.0f, py, "DF1",  uae4all_image_file1[0] != '\0', SWITCH_COLOR_AMIGA_GREEN);
    switch_draw_led(px + 204.0f, py, "HDF",  uae4all_hard_file0[0] != '\0', SWITCH_COLOR_AMIGA_ORANGE);
    switch_draw_led(px + 272.0f, py, "CD32", cdrom_is_inserted != 0, SWITCH_COLOR_CYAN_BRIGHT);
    py += 34.0f;

    char m_df0[96];
    switch_truncate_text(get_filename_only(uae4all_image_file0), 380.0f, 0.80f, m_df0, sizeof(m_df0));
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.80f, "Floppy: %s", m_df0);
    py += 24.0f;
    char m_hd[96];
    const char *hd_src = mainMenu_whdload_game[0] ? mainMenu_whdload_game :
        (current_cd_image[0] ? get_filename_only(current_cd_image) :
        (uae4all_hard_file0[0] ? get_filename_only(uae4all_hard_file0) :
        (uae4all_hard_dir[0] ? uae4all_hard_dir : "None")));
    switch_truncate_text(hd_src, 380.0f, 0.80f, m_hd, sizeof(m_hd));
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.80f, "CD / HD: %s", m_hd);
    py += 24.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.80f, "Screen: %s  |  Style: %s",
        mainMenu_displayAuto ? "Auto Fit" : "Manual",
        switch_shader_label(mainMenu_shader));

    switch_draw_vision_info_line(348.0f, "Menu:", hub_items[*selected_item].title, SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(372.0f, "Info:", hub_items[*selected_item].desc, SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_vision_info_line(396.0f, "Status:", emulating ? "Game Paused - Ready to Resume" : "Ready to Start", emulating ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_TEXT_MUTED);
    switch_draw_vision_info_line(420.0f, "Tip:", "Press (+) anytime while playing for Quick Save/Disk Menu", SWITCH_COLOR_TEXT_FOLDER);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Open", SWITCH_GLYPH_B, "Games", SWITCH_GLYPH_PLUS, "Play Now");
}

void switch_view_presets(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    static const struct {
        const char *name;
        const char *tag;
        const char *specs;
        const char *rec;
        const char *rom_hint;
    } presets[7] = {
        { "< Back to Hub",               "BACK",  "Return to System Hub",                          "Keep current hardware configuration",      "" },
        { "Amiga 500 (OCS KS 1.3)",      "A500",  "68000 7MHz | KS 1.3 | 512K Chip + 512K Slow",   "Best for 95% of classic games (1985-1993)", "kick13.rom" },
        { "Amiga 500+ (ECS KS 2.04)",    "A500+", "68000 7MHz | KS 2.04 | 1MB Chip + 1MB Fast",    "Late ECS games & demos",                   "kick20.rom" },
        { "Amiga 600 (ECS KS 2.05)",     "A600",  "68000 7MHz | KS 2.05 | 2MB Chip + 8MB Fast",    "Amiga 600 ECS titles & Workbench",         "kick37350.A600" },
        { "Amiga 1200 (AGA KS 3.1)",     "A1200", "68020 14MHz | KS 3.1 | 2MB Chip + 4MB Fast",    "Required for AGA games & WHDLoad AGA",     "kick31.rom" },
        { "Amiga CD32 (Console)",        "CD32",  "68020 14MHz | CD32 ROM + Ext | Akiko",          "Boot CD32 ISO, CUE & CHD disc images",     "kick40060.CD32" },
        { "Amiga Custom ROM",            "CUST",  "68020 14MHz | Custom Kickstart | 2M + 8M Fast", "Uses kickcustom.rom / custom.rom",         "kickcustom.rom" }
    };

    const int total_items = 7;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_PRESETS, input, selected_item, total_items, 4, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_SYSTEM_HUB);
        return;
    }

    if (activate && *selected_item >= 1) {
        int ks_ok = 0;
        const char *applied_msg = "";
        int p = *selected_item;
        if (p == 1) {
            cdrom_close_image(); cdrom_audio_stop(); cdrom_set_cd32_mode(0);
            if (mainMenu_drives < 1) { mainMenu_drives = 1; nr_drives = 1; }
            kickstart = 1; extfile[0] = '\0';
            mainMenu_CPU_model = 0; mainMenu_chipset = 0;
            mainMenu_chipMemory = 0; mainMenu_slowMemory = 1; mainMenu_fastMemory = 0;
            applied_msg = "Amiga 500 (OCS 1.3, 512K+512K RAM) configured!";
        } else if (p == 2) {
            cdrom_close_image(); cdrom_audio_stop(); cdrom_set_cd32_mode(0);
            if (mainMenu_drives < 1) { mainMenu_drives = 1; nr_drives = 1; }
            kickstart = 2; extfile[0] = '\0';
            mainMenu_CPU_model = 0; mainMenu_chipset = 1;
            mainMenu_chipMemory = 1; mainMenu_slowMemory = 0; mainMenu_fastMemory = 1;
            applied_msg = "Amiga 500+ (ECS 2.04, 1MB+1MB RAM) configured!";
        } else if (p == 3) {
            cdrom_close_image(); cdrom_audio_stop(); cdrom_set_cd32_mode(0);
            if (mainMenu_drives < 1) { mainMenu_drives = 1; nr_drives = 1; }
            kickstart = 11; extfile[0] = '\0';
            mainMenu_CPU_model = 0; mainMenu_chipset = 1;
            mainMenu_chipMemory = 2; mainMenu_slowMemory = 0; mainMenu_fastMemory = 4;
            applied_msg = "Amiga 600 (ECS 2.05, 2MB Chip + 8MB Fast RAM) configured!";
        } else if (p == 4) {
            kickstart = 3; extfile[0] = '\0';
            mainMenu_CPU_model = 1; mainMenu_chipset = 2;
            mainMenu_chipMemory = 2; mainMenu_slowMemory = 0; mainMenu_fastMemory = 3;
            ApplyA1200Profile();
            applied_msg = "Amiga 1200 (AGA 3.1, 68020 2MB+4MB RAM) configured!";
        } else if (p == 5) {
            kickstart = 6;
            mainMenu_CPU_model = 1; mainMenu_chipset = 2;
            mainMenu_chipMemory = 2; mainMenu_slowMemory = 0; mainMenu_fastMemory = 0;
            cdrom_set_cd32_mode(1);
            applied_msg = "Amiga CD32 (Akiko, CD32 Kickstart + Ext) configured!";
        } else {
            cdrom_close_image(); cdrom_audio_stop(); cdrom_set_cd32_mode(0);
            if (mainMenu_drives < 1) { mainMenu_drives = 1; nr_drives = 1; }
            kickstart = 4; extfile[0] = '\0';
            mainMenu_CPU_model = 1; mainMenu_chipset = 2 | 0x100;
            mainMenu_chipMemory = 2; mainMenu_slowMemory = 0; mainMenu_fastMemory = 4;
            applied_msg = "Custom ROM (68020 AGA, 2MB Chip + 8MB Fast RAM) configured!";
        }
        UpdateCPUModelSettings();
        UpdateMemorySettings();
        UpdateChipsetSettings();
        ks_ok = switch_set_kickstart(kickstart, 0);
        bReloadKickstart = 1;
        switch_mark_config_preserved();
        if (ks_ok)
            switch_show_message_box("Preset Applied", applied_msg, "OK (A)");
        else if (p == 5)
            switch_show_kickstart_missing_box("CD32 Kickstart ROM required.", "Add kick40060.CD32 (512 KB) and kick40060.CD32.ext to ./kickstarts", 4);
        else
            switch_show_kickstart_missing_box("Required Kickstart ROM for this preset was not found.", presets[p].rom_hint, p - 1);
    }

    switch_draw_vision_frame("PRESETS");
    int scr = s_scroll_offset[SWITCH_SCREEN_PRESETS];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, presets[i].name, presets[i].tag, *selected_item == i, i == 0, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "PRESETS", presets[*selected_item].tag,
        switch_kickstart_ready() ? "ROM OK" : "NO ROM", NULL, false);

    switch_draw_preview_panel_box("HARDWARE PROFILE PREVIEW");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 52.0f;
    switch_draw_text(px, py, SWITCH_COLOR_CYAN_BRIGHT, 1.05f, presets[*selected_item].name);
    py += 34.0f;
    switch_draw_text(px, py, SWITCH_COLOR_TEXT_WHITE, 0.85f, presets[*selected_item].specs);
    py += 28.0f;
    switch_draw_text(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.82f, presets[*selected_item].rec);
    py += 40.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.80f, "Active Kickstart: %s",
        kickstarts_rom_names[kickstart % KICKSTART_ROM_COUNT]);

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Profile:", presets[*selected_item].name, SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Specs:", presets[*selected_item].specs, SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "ROM File:", presets[*selected_item].rom_hint[0] ? presets[*selected_item].rom_hint : "Any", SWITCH_COLOR_AMIGA_ORANGE);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Apply Preset", SWITCH_GLYPH_B, "Hub", SWITCH_GLYPH_PLUS, "Boot Amiga");
}

void switch_view_cd32(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 7;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_CD32, input, selected_item, total_items, 4, &activate, &lr_dir, &back_btn);
    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_ADVANCED);
        return;
    }

    if (lr_dir != 0) {
        if (*selected_item == 4)
            mainMenu_joyPort = (mainMenu_joyPort == 1) ? 2 : 1;
        else if (*selected_item == 5)
            mainMenu_customControls = 1 - mainMenu_customControls;
    }

    if (activate) {
        switch (*selected_item) {
        case 1: {
            char new_file[512];
            new_file[0] = '\0';
            int res = switch_gui_run_browser(new_file, currentDir[0] ? currentDir : "./roms", 8);
            if (res == 1 && new_file[0] != '\0') {
                switch_reset_media_state();
                if (cdrom_open_image(new_file)) {
                    mainMenu_whdload_game[0] = '\0';
                    ApplyCd32Profile();
                    switch_set_kickstart(kickstart, 0);
                    bReloadKickstart = 1;
                    switch_show_message_box("CD32 Image", "CD image mounted and CD32 profile applied.", "OK (A)");
                } else {
                    switch_show_message_box("CD32 Error", "Unable to open selected CD image.", "OK (A)");
                }
            }
            break;
        }
        case 2:
            if (!cdrom_is_inserted && current_cd_image[0] == '\0') {
                switch_show_message_box("CD32 Notice", "Insert an ISO, CUE, BIN or CHD CD image first.", "OK (A)");
            } else {
                ApplyCd32Profile();
                switch_set_kickstart(6, 0);
                if (!switch_kickstart_ready()) {
                    switch_show_kickstart_missing_box("CD32 Kickstart ROM required.", "Add kick40060.CD32 (512 KB) and kick40060.CD32.ext to ./kickstarts", 4);
                } else {
                    gui_update();
                    mainMenu_case = MAIN_MENU_CASE_RESET;
                    return;
                }
            }
            break;
        case 3:
            cdrom_close_image();
            cdrom_set_cd32_mode(0);
            switch_show_message_box("CD32 Image", "CD image ejected.", "OK (A)");
            break;
        case 4:
            mainMenu_joyPort = (mainMenu_joyPort == 1) ? 2 : 1;
            break;
        case 5:
            mainMenu_customControls = 1 - mainMenu_customControls;
            break;
        case 6:
            switch_gui_set_screen(SWITCH_SCREEN_CUSTOM_REMAP);
            return;
        }
    }

    char img_row[80];
    snprintf(img_row, sizeof(img_row), "Disc Image: %s", current_cd_image[0] ? get_filename_only(current_cd_image) : "None");
    const char *titles[7] = {
        "< Back to Hub",
        img_row,
        "Boot Amiga CD32 Now",
        "Eject CD Image",
        "Joystick Port",
        "Custom Controls",
        "CD32 / Pad Remapping..."
    };
    const char *tags[7] = {
        "BACK",
        cdrom_is_inserted ? "CD32" : "EMPTY",
        "RUN",
        "EJECT",
        (mainMenu_joyPort == 1) ? "P0" : "P1",
        mainMenu_customControls ? "ON" : "OFF",
        "MAP"
    };

    switch_draw_vision_frame("CD32");
    int scr = s_scroll_offset[SWITCH_SCREEN_CD32];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, titles[i], tags[i], *selected_item == i, i == 0 || i == 6, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "CD32", cdrom_is_inserted ? "DISC" : "NONE", "AKIKO", NULL, cdrom_is_inserted != 0);

    switch_draw_preview_panel_box("AMIGA CD32 CONSOLE");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 48.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.88f, "State: %s  |  CD32 Mode: %s",
        cdrom_is_inserted ? "DISC LOADED" : "NO DISC", cdrom_is_cd32_mode() ? "ENABLED" : "OFF");
    py += 28.0f;
    if (cdrom_is_inserted) {
        switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.82f, "Tracks: %d  |  Sectors: %u",
            cdrom_get_track_count(), (unsigned int)cdrom_get_capacity());
    } else {
        switch_draw_text(px, py, SWITCH_COLOR_TEXT_MUTED, 0.82f, "Supported formats: .ISO, .CUE/.BIN, .CHD");
    }
    py += 30.0f;
    switch_draw_text(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.80f, "Required BIOS: kick40060.CD32 + kick40060.CD32.ext");
    py += 26.0f;
    switch_draw_text(px, py, SWITCH_COLOR_TEXT_MUTED, 0.78f, "Place CD32 Kickstarts inside ./kickstarts/ or ./data/kickstarts/");

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Action:", titles[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Disc:", current_cd_image[0] ? current_cd_image : "No CD32 image inserted", SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Select", SWITCH_GLYPH_B, "Hub", SWITCH_GLYPH_PLUS, "Boot CD32");
}

void switch_view_hardware(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 17;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_HARDWARE, input, selected_item, total_items, 8, &activate, &lr_dir, &back_btn);
    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_ADVANCED);
        return;
    }

    if (activate && *selected_item == 15) {
        char new_file[512];
        new_file[0] = '\0';
        int res = switch_gui_run_browser(new_file, currentDir[0] ? currentDir : "./roms", 8);
        if (res == 1) {
            switch_reset_media_state();
            if (cdrom_open_image(new_file)) {
                mainMenu_whdload_game[0] = '\0';
                ApplyCd32Profile();
                switch_set_kickstart(kickstart, 0);
                bReloadKickstart = 1;
                switch_show_message_box("CD32 Image", "CD image inserted and CD32 profile applied.", "OK (A)");
            } else {
                switch_show_message_box("CD32 Image Error", "The selected image could not be opened.", "OK (A)");
            }
        }
    }
    if ((input->pressed & SWITCH_BTN_Y) && *selected_item == 15) {
        cdrom_close_image();
        cdrom_set_cd32_mode(0);
        switch_show_message_box("CD32 Image", "CD image ejected.", "OK (A)");
    }

    int dir = 0;
    if (lr_dir != 0) dir = lr_dir;
    else if (activate && *selected_item >= 1 && *selected_item != 15) dir = 1;

    if (dir != 0) {
        switch (*selected_item) {
            case 1:
                kickstart = (kickstart + dir + KICKSTART_ROM_COUNT) % KICKSTART_ROM_COUNT;
                bReloadKickstart = 1;
                switch_set_kickstart(kickstart, 1);
                break;
            case 2:
                mainMenu_CPU_model = (mainMenu_CPU_model + dir + 2) % 2;
                bReloadKickstart = 1;
                UpdateCPUModelSettings();
                break;
            case 3:
                mainMenu_CPU_speed = (mainMenu_CPU_speed + dir + 4) % 4;
                break;
            case 4: {
                int cs = mainMenu_chipset & 0x00ff;
                cs = (cs + dir + 3) % 3;
                mainMenu_chipset = (mainMenu_chipset & 0xff00) | cs;
                bReloadKickstart = 1;
                UpdateChipsetSettings();
                break;
            }
            case 5: {
                int blit = (mainMenu_chipset & 0xff00) >> 8;
                blit = (blit + dir + 3) % 3;
                mainMenu_chipset = (mainMenu_chipset & 0x00ff) | (blit << 8);
                UpdateChipsetSettings();
                break;
            }
            case 6:
                mainMenu_cycleExact = 1 - mainMenu_cycleExact;
                UpdateChipsetSettings();
                break;
            case 7:
                mainMenu_spriteCollisions = (mainMenu_spriteCollisions + dir + 2) % 2;
                break;
            case 8:
                mainMenu_chipMemory = (mainMenu_chipMemory + dir + 4) % 4;
                bReloadKickstart = 1;
                UpdateMemorySettings();
                break;
            case 9:
                mainMenu_fastMemory = (mainMenu_fastMemory + dir + 5) % 5;
                bReloadKickstart = 1;
                UpdateMemorySettings();
                break;
            case 10:
                mainMenu_slowMemory = (mainMenu_slowMemory + dir + 4) % 4;
                bReloadKickstart = 1;
                UpdateMemorySettings();
                break;
            case 11:
                mainMenu_rtgMemory = (mainMenu_rtgMemory + dir + 3) % 3;
                bReloadKickstart = 1;
                UpdateMemorySettings();
                break;
            case 12: {
                int s_idx = !mainMenu_sound ? 0 : (sound_rate == 22050 ? 1 : (sound_rate == 48000 ? 3 : 2));
                s_idx = (s_idx + dir + 4) % 4;
                if (s_idx == 0) { mainMenu_sound = 0; }
                else {
                    mainMenu_sound = 1;
                    sound_rate = (s_idx == 1) ? 22050 : ((s_idx == 3) ? 48000 : 44100);
                }
                getChanges();
                break;
            }
            case 13:
                mainMenu_soundStereo = 1 - mainMenu_soundStereo;
                getChanges();
                break;
            case 14:
                mainMenu_soundStereoSep = (mainMenu_soundStereoSep + dir + 5) % 5;
                getChanges();
                break;
            case 16:
                mainMenu_midiSynth = 1 - mainMenu_midiSynth;
                midi_synth_set_enabled(mainMenu_midiSynth);
                break;
        }
    }

    const char *ks_names[KICKSTART_ROM_COUNT] = {
        "KS 1.2 A500", "KS 1.3 A500", "KS 2.04 A500+", "KS 3.1 A1200",
        "Custom ROM", "AROS ROM", "KS 3.1 CD32", "KS 1.1 NTSC",
        "KS 1.1 PAL", "KS 1.2", "KS 2.04", "KS 2.05 A600",
        "KS 3.1 A600", "KS 3.0 A1200", "KS 3.1 A1200", "KS 3.0 A4000",
        "KS 3.1 A4000", "CDTV Extended"
    };
    const char *cpu_names[2] = { "68000 (7 MHz)", "68020 (14 MHz AGA)" };
    const char *cpu_speeds[4] = { "7 MHz (1x)", "14 MHz (2x)", "28 MHz (4x)", "56 MHz (8x)" };
    const char *chipset_names[3] = { "OCS", "ECS", "AGA" };
    const char *blitter_names[3] = { "Normal", "Immediate", "Improved" };
    const char *sprite_names[2] = { "Disabled", "Enabled" };
    const char *chip_names[4] = { "512 KB", "1 MB", "2 MB", "None" };
    const char *fast_names[5] = { "None", "1 MB", "2 MB", "4 MB", "8 MB" };
    const char *slow_names[4] = { "None", "512 KB", "1 MB", "1.5 MB" };
    const char *rtg_names[3] = { "Disabled", "2 MB", "4 MB" };
    const char *snd_names[4] = { "Muted", "22050 Hz", "44100 Hz", "48000 Hz" };
    const char *chan_names[2] = { "Mono", "Stereo" };
    const char *sep_names[5] = { "0%", "25%", "50%", "75%", "100%" };

    int curr_snd = !mainMenu_sound ? 0 : (sound_rate == 22050 ? 1 : (sound_rate == 48000 ? 3 : 2));
    int curr_cs = (mainMenu_chipset & 0xff); if (curr_cs < 0 || curr_cs > 2) curr_cs = 0;
    int curr_bl = ((mainMenu_chipset & 0xff00) >> 8); if (curr_bl < 0 || curr_bl > 2) curr_bl = 0;

    const char *titles[17] = {
        "< Back to Hub", "Kickstart ROM", "CPU Architecture", "CPU Clock Speed",
        "Amiga Chipset", "Blitter Mode", "Cycle-Exact Blitter", "Sprite Collisions",
        "Chip RAM", "Fast RAM", "Slow / Trapdoor RAM", "RTG VRAM (Picasso96)",
        "Audio Output", "Audio Channels", "Stereo Separation", "CD32 CD Image", "MIDI / MT-32 Synth"
    };
    const char *vals[17] = {
        "Return to Hub",
        ks_names[kickstart % KICKSTART_ROM_COUNT],
        cpu_names[mainMenu_CPU_model % 2],
        cpu_speeds[mainMenu_CPU_speed % 4],
        chipset_names[curr_cs],
        blitter_names[curr_bl],
        mainMenu_cycleExact ? "ON" : "OFF",
        sprite_names[mainMenu_spriteCollisions % 2],
        chip_names[mainMenu_chipMemory % 4],
        fast_names[mainMenu_fastMemory % 5],
        slow_names[mainMenu_slowMemory % 4],
        rtg_names[mainMenu_rtgMemory % 3],
        snd_names[curr_snd],
        chan_names[mainMenu_soundStereo % 2],
        sep_names[mainMenu_soundStereoSep % 5],
        current_cd_image[0] ? get_filename_only(current_cd_image) : "None",
        mainMenu_midiSynth ? "ON" : "OFF"
    };
    const char *tags[17] = {
        "BACK", "ROM", mainMenu_CPU_model ? "020" : "000", cpu_speeds[mainMenu_CPU_speed % 4],
        chipset_names[curr_cs], blitter_names[curr_bl], mainMenu_cycleExact ? "ON" : "OFF",
        mainMenu_spriteCollisions ? "ON" : "OFF", chip_names[mainMenu_chipMemory % 4],
        fast_names[mainMenu_fastMemory % 5], slow_names[mainMenu_slowMemory % 4],
        rtg_names[mainMenu_rtgMemory % 3], snd_names[curr_snd], chan_names[mainMenu_soundStereo % 2],
        sep_names[mainMenu_soundStereoSep % 5], current_cd_image[0] ? "CD32" : "--", mainMenu_midiSynth ? "ON" : "OFF"
    };

    switch_draw_vision_frame("HARDWARE");
    int scr = s_scroll_offset[SWITCH_SCREEN_HARDWARE];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, titles[i], tags[i], *selected_item == i, i == 0, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "HW", chipset_names[curr_cs], mainMenu_CPU_model ? "68020" : "68000", NULL, false);

    switch_draw_preview_panel_box("AMIGA HARDWARE SPECIFICATION");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 46.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.85f, "ROM: %s", kickstarts_rom_names[kickstart % KICKSTART_ROM_COUNT]);
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.82f, "CPU: %s  @  %s", cpu_names[mainMenu_CPU_model % 2], cpu_speeds[mainMenu_CPU_speed % 4]);
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.82f, "Chipset: %s  |  Blitter: %s  |  Cycle-Exact: %s",
        chipset_names[curr_cs], blitter_names[curr_bl], mainMenu_cycleExact ? "ON" : "OFF");
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.82f, "RAM: Chip %s + Fast %s + Slow %s + RTG %s",
        chip_names[mainMenu_chipMemory % 4], fast_names[mainMenu_fastMemory % 5], slow_names[mainMenu_slowMemory % 4], rtg_names[mainMenu_rtgMemory % 3]);
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.82f, "Audio: %s %s (%s)  |  MIDI Synth: %s",
        snd_names[curr_snd], chan_names[mainMenu_soundStereo % 2], sep_names[mainMenu_soundStereoSep % 5], mainMenu_midiSynth ? "ON" : "OFF");

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Setting:", titles[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Value:", vals[*selected_item], SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "ROM Path:", romfile[0] ? romfile : "Missing Kickstart ROM", switch_kickstart_ready() ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_DANGER);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Toggle", SWITCH_GLYPH_DPAD, "Change Value", SWITCH_GLYPH_B, "Hub");
}

void switch_view_display(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 14;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_DISPLAY, input, selected_item, total_items, 6, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_SYSTEM_HUB);
        return;
    }

    if (input->pressed & SWITCH_BTN_Y) {
        if (*selected_item == 8) {
            mainMenu_screenOffsetX = 0;
            getChanges(); switch_reset_auto_display_scaling(); SDL_SetVideoModeScaling(0, 0, 0, 0);
        } else if (*selected_item == 9) {
            mainMenu_screenOffsetY = 0;
            getChanges(); switch_reset_auto_display_scaling(); SDL_SetVideoModeScaling(0, 0, 0, 0);
        }
    }

    int dir = 0;
    if (lr_dir != 0) dir = lr_dir;
    else if (activate && *selected_item >= 1) dir = 1;

    if (dir != 0) {
        switch (*selected_item) {
            case 1:
                mainMenu_displayAuto = 1 - mainMenu_displayAuto; switch_auto_unblock();
                switch_reset_auto_display_scaling();
                break;
            case 2:
                mainMenu_shader = switch_shader_cycle(mainMenu_shader, dir);
                break;
            case 3:
                mainMenu_ntsc = (mainMenu_ntsc + dir + 2) % 2;
                break;
            case 4:
                mainMenu_showStatus = (mainMenu_showStatus + dir + 4) % 4;
                break;
            case 5:
                if (!mainMenu_displayAuto) {
                    int width_group = (presetModeId / 10 + dir + 6) % 6;
                    int height_mode = presetModeId % 10;
                    SetPresetMode(width_group * 10 + height_mode);
                }
                break;
            case 6: {
                int width_group = (presetModeId / 10) * 10;
                int height_mode = (presetModeId % 10 + dir + 10) % 10;
                SetPresetMode(width_group + height_mode);
                break;
            }
            case 7:
                if (!mainMenu_displayAuto) {
                    mainMenu_autoCrop = (mainMenu_autoCrop + dir + 4) % 4;
                    switch_reset_autocrop();
                }
                break;
            case 8:
                mainMenu_screenOffsetX += dir * 4;
                if (mainMenu_screenOffsetX < -256) mainMenu_screenOffsetX = -256;
                if (mainMenu_screenOffsetX > 256) mainMenu_screenOffsetX = 256;
                break;
            case 9:
                mainMenu_screenOffsetY += dir * 4;
                if (mainMenu_screenOffsetY < -256) mainMenu_screenOffsetY = -256;
                if (mainMenu_screenOffsetY > 256) mainMenu_screenOffsetY = 256;
                break;
            case 10:
                mainMenu_frameskip += dir;
                if (mainMenu_frameskip < 0) mainMenu_frameskip = 8;
                if (mainMenu_frameskip > 8) mainMenu_frameskip = 0;
                break;
            case 11:
                mainMenu_cutLeft += dir;
                if (mainMenu_cutLeft < 0) mainMenu_cutLeft = 0;
                if (mainMenu_cutLeft > 100) mainMenu_cutLeft = 100;
                break;
            case 12:
                mainMenu_cutRight += dir;
                if (mainMenu_cutRight < 0) mainMenu_cutRight = 0;
                if (mainMenu_cutRight > 100) mainMenu_cutRight = 100;
                break;
            case 13:
                moveY += dir;
                if (moveY < -26) moveY = -26;
                if (moveY > 128) moveY = 128;
                break;
        }
        getChanges();
        switch_reset_auto_display_scaling();
        SDL_SetVideoModeScaling(0, 0, 0, 0);
    }

    const char *ntsc_names[2] = { "PAL (50 Hz)", "NTSC (60 Hz)" };
    const char *status_names[4] = { "Bottom Bar", "Top Bar", "Disabled", "Vertical" };
    const char *width_names[6] = { "320 px", "640 px", "352 px", "704 px", "384 px", "768 px" };
    const char *autocrop_names[4] = { "Off", "Both (Full)", "Vertical", "Horizontal" };

    char aspect_mode[64];
    if (presetModeId % 10 == 7) snprintf(aspect_mode, sizeof(aspect_mode), "16:9 Fullscreen%s", mainMenu_displayAuto ? " (Auto Fit)" : "");
    else if (presetModeId % 10 == 8) snprintf(aspect_mode, sizeof(aspect_mode), "5:4 Correct%s", mainMenu_displayAuto ? " (Auto Fit)" : "");
    else if (presetModeId % 10 == 9) snprintf(aspect_mode, sizeof(aspect_mode), "16:10 Wide%s", mainMenu_displayAuto ? " (Auto Fit)" : "");
    else snprintf(aspect_mode, sizeof(aspect_mode), "%s", mainMenu_displayAuto ? "Proportional (Auto)" : presetMode);

    char ox_str[48], oy_str[48], fsk_str[24], cl_str[24], cr_str[24], my_str[24];
    snprintf(ox_str, sizeof(ox_str), "%d px (Y: Reset)", mainMenu_screenOffsetX);
    snprintf(oy_str, sizeof(oy_str), "%d px (Y: Reset)", mainMenu_screenOffsetY);
    snprintf(fsk_str, sizeof(fsk_str), "%d", mainMenu_frameskip);
    snprintf(cl_str, sizeof(cl_str), "%d px", mainMenu_cutLeft);
    snprintf(cr_str, sizeof(cr_str), "%d px", mainMenu_cutRight);
    snprintf(my_str, sizeof(my_str), "%d", moveY);

    const char *titles[14] = {
        "< Back",
        "Auto Fit Screen",
        "Picture Style (CRT / Sharp)",
        "TV Region (PAL / NTSC)",
        "LED & FPS Info Bar",
        "Manual Width",
        "Aspect Ratio",
        "Auto Edge Crop",
        "Screen Shift Left/Right",
        "Screen Shift Up/Down",
        "Frameskip (Speed Boost)",
        "Overscan Trim Left",
        "Overscan Trim Right",
        "Vertical Shift"
    };
    const char *vals[14] = {
        "Return to menu",
        mainMenu_displayAuto ? "ON (Recommended)" : "Manual",
        switch_shader_label(mainMenu_shader),
        ntsc_names[mainMenu_ntsc % 2],
        status_names[mainMenu_showStatus % 4],
        mainMenu_displayAuto ? "Handled by Auto Fit" : width_names[(presetModeId / 10) % 6],
        aspect_mode,
        mainMenu_displayAuto ? "Handled by Auto Fit" : autocrop_names[mainMenu_autoCrop % 4],
        ox_str, oy_str, fsk_str, cl_str, cr_str, my_str
    };
    const char *tags[14] = {
        "BACK",
        mainMenu_displayAuto ? "ON" : "OFF",
        "GLSL",
        mainMenu_ntsc ? "60Hz" : "50Hz",
        status_names[mainMenu_showStatus % 4],
        width_names[(presetModeId / 10) % 6],
        "DISP",
        autocrop_names[mainMenu_autoCrop % 4],
        "X", "Y", fsk_str, cl_str, cr_str, my_str
    };

    switch_draw_vision_frame("SCREEN");
    int scr = s_scroll_offset[SWITCH_SCREEN_DISPLAY];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, titles[i], tags[i], *selected_item == i, i == 0, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "VIDEO", mainMenu_displayAuto ? "AUTO" : "MAN",
        mainMenu_ntsc ? "NTSC" : "PAL", NULL, false);

    switch_draw_preview_panel_box("SCREEN & PICTURE PREVIEW");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 46.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.88f, "Auto Fit Screen: %s",
        mainMenu_displayAuto ? "ON (Automatic Best Fit)" : "Manual");
    py += 28.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.85f, "Picture Style: %s", switch_shader_label(mainMenu_shader));
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.82f, "TV Region: %s  |  Status Bar: %s",
        ntsc_names[mainMenu_ntsc % 2], status_names[mainMenu_showStatus % 4]);
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.82f, "Aspect: %s  |  Shift: %+d, %+d",
        aspect_mode, mainMenu_screenOffsetX, mainMenu_screenOffsetY);
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.82f, "Trim Left/Right: %d / %d px  |  Frameskip: %d",
        mainMenu_cutLeft, mainMenu_cutRight, mainMenu_frameskip);

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Option:", titles[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Value:", vals[*selected_item], SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "Tip:", "Keep Auto Fit ON for full borderless picture", SWITCH_COLOR_TEXT_MUTED);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Toggle", SWITCH_GLYPH_DPAD, "Adjust", SWITCH_GLYPH_B, "Back");
}

static bool s_mouse_modal_open = false;
static int s_mouse_modal_selected = 0;

static void switch_view_mouse_subscreen(SwitchInputState *input, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 9;
    if (s_mouse_modal_selected < 0) s_mouse_modal_selected = 0;
    if (s_mouse_modal_selected >= total_items) s_mouse_modal_selected = total_items - 1;

    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_CONTROLS, input, &s_mouse_modal_selected, total_items, 4, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && s_mouse_modal_selected == 0)) {
        s_mouse_modal_open = false;
        s_scroll_offset[SWITCH_SCREEN_CONTROLS] = 0;
        return;
    }

    int dir = 0;
    if (lr_dir != 0) dir = lr_dir;
    else if (activate && s_mouse_modal_selected >= 1) dir = 1;

    if (dir != 0) {
        switch (s_mouse_modal_selected) {
            case 1:
                mainMenu_mouseDevice = (mainMenu_mouseDevice + dir + 4) % 4;
                mainMenu_leftStickMouse = (mainMenu_mouseDevice == 1) ? 1 : 0;
                mainMenu_mouseEmulation = (mainMenu_mouseDevice != 2) ? 1 : 0;
                break;
            case 2:
                mainMenu_mouseMultiplier += dir;
                if (mainMenu_mouseMultiplier < 1) mainMenu_mouseMultiplier = 1;
                if (mainMenu_mouseMultiplier > 10) mainMenu_mouseMultiplier = 10;
                break;
            case 3:
                mainMenu_mouseAcceleration = (mainMenu_mouseAcceleration + dir + 4) % 4;
                break;
            case 4:
                mainMenu_mouseSlowFactor = (mainMenu_mouseSlowFactor + dir + 4) % 4;
                break;
            case 5:
                mainMenu_mouseSlowButton = (mainMenu_mouseSlowButton + dir + 9) % 9;
                break;
            case 6:
                mainMenu_mouseFastFactor = (mainMenu_mouseFastFactor + dir + 5) % 5;
                break;
            case 7:
                mainMenu_mouseFastButton = (mainMenu_mouseFastButton + dir + 9) % 9;
                break;
            case 8:
                mainMenu_mouseSwapButtons = 1 - mainMenu_mouseSwapButtons;
                break;
        }
    }

    static const char *device_names[4] = { "Right Analog Stick", "Left Analog Stick", "Touchscreen Only", "D-Pad" };
    static const char *accel_names[4] = { "Linear", "Low Curve", "Medium Curve", "High Curve" };
    static const char *slow_names[4] = { "0.50x", "0.25x", "0.125x", "0.0625x" };
    static const char *fast_names[5] = { "1.5x", "2.0x", "3.0x", "4.0x", "5.0x" };
    static const char *trig_names[9] = { "None", "ZR", "ZL", "R", "L", "R3", "L3", "Y", "X" };

    char speed_buf[24];
    snprintf(speed_buf, sizeof(speed_buf), "%dx", mainMenu_mouseMultiplier);

    const char *titles[9] = {
        "< Back to Controls", "Mouse Input Device", "Mouse Sensitivity",
        "Pointer Acceleration", "Precision Slow Factor", "Slow Mouse Trigger",
        "Fast Boost Factor", "Fast Mouse Trigger", "Swap Mouse L / R Buttons"
    };
    const char *vals[9] = {
        "Return", device_names[mainMenu_mouseDevice % 4], speed_buf,
        accel_names[mainMenu_mouseAcceleration % 4], slow_names[mainMenu_mouseSlowFactor % 4],
        trig_names[mainMenu_mouseSlowButton % 9], fast_names[mainMenu_mouseFastFactor % 5],
        trig_names[mainMenu_mouseFastButton % 9], mainMenu_mouseSwapButtons ? "Swapped" : "Standard"
    };
    const char *tags[9] = {
        "BACK", device_names[mainMenu_mouseDevice % 4], speed_buf,
        accel_names[mainMenu_mouseAcceleration % 4], slow_names[mainMenu_mouseSlowFactor % 4],
        trig_names[mainMenu_mouseSlowButton % 9], fast_names[mainMenu_mouseFastFactor % 5],
        trig_names[mainMenu_mouseFastButton % 9], mainMenu_mouseSwapButtons ? "ON" : "OFF"
    };

    switch_draw_vision_frame("MOUSE");
    for (int i = 0; i < total_items; i++)
        switch_draw_vision_row(i, titles[i], tags[i], s_mouse_modal_selected == i, i == 0, false);
    switch_draw_vision_scrollbar(s_mouse_modal_selected, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "MOUSE", speed_buf, trig_names[mainMenu_mouseFastButton % 9], NULL, false);

    switch_draw_preview_panel_box("AMIGA MOUSE SETTINGS");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 48.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.88f, "Device: %s", device_names[mainMenu_mouseDevice % 4]);
    py += 28.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.85f, "Sensitivity: %dx  |  Curve: %s",
        mainMenu_mouseMultiplier, accel_names[mainMenu_mouseAcceleration % 4]);
    py += 28.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.82f, "Precision: %s (%s)  |  Boost: %s (%s)",
        slow_names[mainMenu_mouseSlowFactor % 4], trig_names[mainMenu_mouseSlowButton % 9],
        fast_names[mainMenu_mouseFastFactor % 5], trig_names[mainMenu_mouseFastButton % 9]);

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Parameter:", titles[s_mouse_modal_selected], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Value:", vals[s_mouse_modal_selected], SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Cycle", SWITCH_GLYPH_DPAD, "Adjust", SWITCH_GLYPH_B, "Controls");
}

void switch_view_custom_remap(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 19;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_CUSTOM_REMAP, input, selected_item, total_items, 8, &activate, &lr_dir, &back_btn);

    int c = mainMenu_custom_currentlyEditingControllerNr;
    if (c < 0 || c >= MAX_NUM_CONTROLLERS) c = 0;

    if (back_btn || (activate && *selected_item == 0)) {
        mapback_custom_controls();
        remap_custom_controls();
        switch_gui_set_screen(SWITCH_SCREEN_CONTROLS);
        return;
    }

    if (activate && *selected_item == 18) {
        mainMenu_custom_up[c] = -5; mainMenu_custom_down[c] = -6;
        mainMenu_custom_left[c] = -7; mainMenu_custom_right[c] = -8;
        mainMenu_custom_stickup[c] = -5; mainMenu_custom_stickdown[c] = -6;
        mainMenu_custom_stickleft[c] = -7; mainMenu_custom_stickright[c] = -8;
        mainMenu_custom_A[c] = -3; mainMenu_custom_B[c] = -4;
        mainMenu_custom_X[c] = 23; mainMenu_custom_Y[c] = 27;
        mainMenu_custom_L[c] = 0; mainMenu_custom_R[c] = 0;
        mapback_custom_controls();
        remap_custom_controls();
        switch_show_message_box("Controls Reset", "Controller mappings reset to default Amiga layout.", "OK (A)");
    }

    int dir = 0;
    if (lr_dir != 0) dir = lr_dir;
    else if (activate && *selected_item >= 1 && *selected_item < 18) dir = 1;

    if (dir != 0) {
        switch (*selected_item) {
            case 1: mainMenu_customControls = 1 - mainMenu_customControls; break;
            case 2: mainMenu_custom_currentlyEditingControllerNr = (c + dir + MAX_NUM_CONTROLLERS) % MAX_NUM_CONTROLLERS; break;
            case 3: mainMenu_custom_controlSet = (mainMenu_custom_controlSet + dir + 6) % 6; remap_custom_controls(); break;
            case 4: mainMenu_custom_up[c] = vita_cycle_custom_action(mainMenu_custom_up[c], dir); break;
            case 5: mainMenu_custom_down[c] = vita_cycle_custom_action(mainMenu_custom_down[c], dir); break;
            case 6: mainMenu_custom_left[c] = vita_cycle_custom_action(mainMenu_custom_left[c], dir); break;
            case 7: mainMenu_custom_right[c] = vita_cycle_custom_action(mainMenu_custom_right[c], dir); break;
            case 8: mainMenu_custom_stickup[c] = vita_cycle_custom_action(mainMenu_custom_stickup[c], dir); break;
            case 9: mainMenu_custom_stickdown[c] = vita_cycle_custom_action(mainMenu_custom_stickdown[c], dir); break;
            case 10: mainMenu_custom_stickleft[c] = vita_cycle_custom_action(mainMenu_custom_stickleft[c], dir); break;
            case 11: mainMenu_custom_stickright[c] = vita_cycle_custom_action(mainMenu_custom_stickright[c], dir); break;
            case 12: mainMenu_custom_A[c] = vita_cycle_custom_action(mainMenu_custom_A[c], dir); break;
            case 13: mainMenu_custom_B[c] = vita_cycle_custom_action(mainMenu_custom_B[c], dir); break;
            case 14: mainMenu_custom_X[c] = vita_cycle_custom_action(mainMenu_custom_X[c], dir); break;
            case 15: mainMenu_custom_Y[c] = vita_cycle_custom_action(mainMenu_custom_Y[c], dir); break;
            case 16: mainMenu_custom_L[c] = vita_cycle_custom_action(mainMenu_custom_L[c], dir); break;
            case 17: mainMenu_custom_R[c] = vita_cycle_custom_action(mainMenu_custom_R[c], dir); break;
        }
        mapback_custom_controls();
        remap_custom_controls();
    }

    c = mainMenu_custom_currentlyEditingControllerNr;
    if (c < 0 || c >= MAX_NUM_CONTROLLERS) c = 0;
    const char *pad_names[8] = { "Pad 1", "Pad 2", "Pad 3", "Pad 4", "Pad 5", "Pad 6", "Pad 7", "Pad 8" };
    const char *prof_names[6] = { "Set 1", "Set 2 (Pinball)", "Set 3", "Set 4", "Set 5", "Set 6" };

    const char *titles[19] = {
        "< Back to Controls", "Custom Controls Toggle", "Controller Slot (1-8)", "Control Set (1-6)",
        "D-Pad UP", "D-Pad DOWN", "D-Pad LEFT", "D-Pad RIGHT",
        "Stick UP", "Stick DOWN", "Stick LEFT", "Stick RIGHT",
        "Button A", "Button B", "Button X", "Button Y",
        "L Shoulder", "R Shoulder", "Reset Controller to Default"
    };
    const char *vals[19] = {
        "Save & Exit",
        mainMenu_customControls ? "Enabled" : "Disabled",
        pad_names[c],
        prof_names[mainMenu_custom_controlSet % 6],
        vita_get_custom_action_name(mainMenu_custom_up[c]),
        vita_get_custom_action_name(mainMenu_custom_down[c]),
        vita_get_custom_action_name(mainMenu_custom_left[c]),
        vita_get_custom_action_name(mainMenu_custom_right[c]),
        vita_get_custom_action_name(mainMenu_custom_stickup[c]),
        vita_get_custom_action_name(mainMenu_custom_stickdown[c]),
        vita_get_custom_action_name(mainMenu_custom_stickleft[c]),
        vita_get_custom_action_name(mainMenu_custom_stickright[c]),
        vita_get_custom_action_name(mainMenu_custom_A[c]),
        vita_get_custom_action_name(mainMenu_custom_B[c]),
        vita_get_custom_action_name(mainMenu_custom_X[c]),
        vita_get_custom_action_name(mainMenu_custom_Y[c]),
        vita_get_custom_action_name(mainMenu_custom_L[c]),
        vita_get_custom_action_name(mainMenu_custom_R[c]),
        "Restore Default"
    };

    switch_draw_vision_frame("REMAP");
    int scr = s_scroll_offset[SWITCH_SCREEN_CUSTOM_REMAP];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        const char *tag = (i == 0) ? "BACK" : ((i == 1) ? (mainMenu_customControls ? "ON" : "OFF") : ((i == 18) ? "RST" : "KEY"));
        switch_draw_vision_row(slot, titles[i], tag, *selected_item == i, i == 0, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "REMAP", pad_names[c], mainMenu_customControls ? "ON" : "OFF", NULL, mainMenu_customControls != 0);

    switch_draw_preview_panel_box("CONTROLLER MAPPING (UP TO 8 PADS)");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 46.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.85f, "Editing: %s  |  Profile: %s  |  Active: %s",
        pad_names[c], prof_names[mainMenu_custom_controlSet % 6], mainMenu_customControls ? "YES" : "NO");
    py += 28.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.82f, "A: %s  |  B: %s",
        vita_get_custom_action_name(mainMenu_custom_A[c]), vita_get_custom_action_name(mainMenu_custom_B[c]));
    py += 24.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.82f, "X: %s  |  Y: %s",
        vita_get_custom_action_name(mainMenu_custom_X[c]), vita_get_custom_action_name(mainMenu_custom_Y[c]));
    py += 24.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.82f, "L: %s  |  R: %s",
        vita_get_custom_action_name(mainMenu_custom_L[c]), vita_get_custom_action_name(mainMenu_custom_R[c]));

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Button:", titles[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Mapping:", vals[*selected_item], SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Cycle Action", SWITCH_GLYPH_DPAD, "Prev / Next", SWITCH_GLYPH_B, "Save & Back");
}

void switch_view_controls(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    if (s_mouse_modal_open) {
        switch_view_mouse_subscreen(input, sysinfo);
        return;
    }

    const int total_items = 17;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_CONTROLS, input, selected_item, total_items, 8, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_SYSTEM_HUB);
        return;
    }

    int dir = 0;
    if (lr_dir != 0) dir = lr_dir;
    else if (activate && *selected_item >= 1) dir = 1;

    if (activate && *selected_item == 5) {
        s_mouse_modal_open = true;
        s_mouse_modal_selected = 0;
        return;
    }
    if (activate && *selected_item == 16) {
        switch_gui_set_screen(SWITCH_SCREEN_CUSTOM_REMAP);
        return;
    }

    if (dir != 0 && *selected_item != 5 && *selected_item != 16) {
        switch (*selected_item) {
            case 1:  mainMenu_joyPort = (mainMenu_joyPort == 1) ? 2 : 1; break;
            case 2:  mainMenu_singleJoycons = 1 - mainMenu_singleJoycons; update_joycon_mode(); break;
            case 3:
                mainMenu_diskSoundVolume += dir * 25;
                if (mainMenu_diskSoundVolume < 0) mainMenu_diskSoundVolume = 100;
                if (mainMenu_diskSoundVolume > 100) mainMenu_diskSoundVolume = 0;
                disk_sound_set_volume(mainMenu_diskSoundVolume);
                break;
            case 4:  mainMenu_pinballMode = 1 - mainMenu_pinballMode; saveconfig(1); break;
            case 6:  mainMenu_touchControls = (mainMenu_touchControls + 3 + dir) % 3; break;
            case 7:  mainMenu_vkbdLanguage = (mainMenu_vkbdLanguage + 4 + dir) % 4; vkbd_quit(); vkbd_init(); break;
            case 8:  mainMenu_vkbdStyle = (mainMenu_vkbdStyle + 4 + dir) % 4; vkbd_quit(); vkbd_init(); break;
            case 9:  mainMenu_vkbdTransparency = (mainMenu_vkbdTransparency + 4 + dir) % 4; vkbd_quit(); vkbd_init(); break;
            case 10: mainMenu_vkbdPosition = (mainMenu_vkbdPosition + 3 + dir) % 3; vkbd_quit(); vkbd_init(); break;
            case 11: mainMenu_autofire = (mainMenu_autofire + 4 + dir) % 4; break;
            case 12: mainMenu_autofireMode = 1 - mainMenu_autofireMode; break;
            case 13: mainMenu_autoEjectFloppy = 1 - mainMenu_autoEjectFloppy; break;
            case 14:
                mainMenu_deadZone += dir * 1000;
                if (mainMenu_deadZone < 1000) mainMenu_deadZone = 1000;
                if (mainMenu_deadZone > 25000) mainMenu_deadZone = 25000;
                break;
            case 15: mainMenu_numPlayers = (mainMenu_numPlayers - 1 + 8 + dir) % 8 + 1; break;
        }
    }

    static const char *touch_modes[3] = { "Direct Touch", "Trackpad", "Disabled" };
    static const char *vkbd_langs[4] = { "English (US)", "English (UK)", "German (DE)", "French (FR)" };
    static const char *vkbd_styles[4] = { "Amiga 500", "Amiga 1200", "Workbench 1.3", "Amiga CDTV" };
    static const char *vkbd_trans[4] = { "100% Opaque", "75% Alpha", "50% Alpha", "25% Alpha" };
    static const char *vkbd_pos[3] = { "Bottom", "Top", "Center" };
    static const char *autofire_names[4] = { "Off", "Light (4/s)", "Medium (8/s)", "Turbo (16/s)" };

    char dz_buf[24], pl_buf[32], dvol_buf[48], dvol_tag[16];
    snprintf(dz_buf, sizeof(dz_buf), "%d%%", (int)((float)mainMenu_deadZone / 32768.0f * 100.0f));
    snprintf(pl_buf, sizeof(pl_buf), "%d Player%s", mainMenu_numPlayers, mainMenu_numPlayers == 1 ? "" : "s");
    snprintf(dvol_buf, sizeof(dvol_buf), "%d%% (Floppy ADF/IPF only)", mainMenu_diskSoundVolume);
    snprintf(dvol_tag, sizeof(dvol_tag), "%d%%", mainMenu_diskSoundVolume);

    const char *titles[17] = {
        "< Back", "Player 1 Port", "2P Single Joy-Con Split", "Floppy Drive Click Sound",
        "Pinball Flippers (L / R)", "Mouse Settings...", "Touchscreen Mode", "Keyboard Language",
        "Keyboard Theme", "Keyboard Opacity", "Keyboard Position", "Autofire Speed",
        "Autofire Style", "Auto-Eject Floppy (WHDLoad)", "Stick Deadzone", "Number of Players (1-8)",
        "Custom Button Mapping..."
    };
    const char *vals[17] = {
        "Return to menu",
        (mainMenu_joyPort == 1) ? "Port 0 (Mouse / Alt)" : "Port 1 (Standard Gamepad)",
        mainMenu_singleJoycons ? "Enabled (2P Split)" : "Disabled",
        dvol_buf,
        mainMenu_pinballMode ? "Enabled" : "Disabled",
        "Mouse speed and triggers",
        touch_modes[mainMenu_touchControls % 3],
        vkbd_langs[mainMenu_vkbdLanguage % 4],
        vkbd_styles[mainMenu_vkbdStyle % 4],
        vkbd_trans[mainMenu_vkbdTransparency % 4],
        vkbd_pos[mainMenu_vkbdPosition % 3],
        autofire_names[mainMenu_autofire % 4],
        mainMenu_autofireMode ? "Always Continuous" : "Hold Fire (A)",
        mainMenu_autoEjectFloppy ? "ON" : "OFF",
        dz_buf,
        pl_buf,
        "Remap 8 Switch controllers + 6 profiles"
    };
    const char *tags[17] = {
        "BACK", (mainMenu_joyPort == 1) ? "P0" : "P1", mainMenu_singleJoycons ? "ON" : "OFF",
        dvol_tag, mainMenu_pinballMode ? "ON" : "OFF", "INPUT", touch_modes[mainMenu_touchControls % 3],
        "KBD", "KBD", "KBD", vkbd_pos[mainMenu_vkbdPosition % 3], autofire_names[mainMenu_autofire % 4],
        mainMenu_autofireMode ? "CONT" : "HOLD", mainMenu_autoEjectFloppy ? "ON" : "OFF",
        dz_buf, pl_buf, "REMAP"
    };

    switch_draw_vision_frame("INPUT");
    int scr = s_scroll_offset[SWITCH_SCREEN_CONTROLS];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        switch_draw_vision_row(slot, titles[i], tags[i], *selected_item == i, i == 0 || i == 5 || i == 16, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "INPUT", (mainMenu_joyPort == 1) ? "PORT 0" : "PORT 1",
        mainMenu_singleJoycons ? "2P JCON" : "1P FULL", NULL, false);

    switch_draw_preview_panel_box("CONTROLS & AUDIO SUMMARY");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 46.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.85f, "Port: %s  |  Players: %d  |  2P Joy-Con: %s",
        (mainMenu_joyPort == 1) ? "Port 0" : "Port 1", mainMenu_numPlayers, mainMenu_singleJoycons ? "ON" : "OFF");
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.82f, "Floppy Sound: %s  |  Touch: %s",
        dvol_tag, touch_modes[mainMenu_touchControls % 3]);
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_MUTED, 0.82f, "Autofire: %s (%s)  |  Deadzone: %s",
        autofire_names[mainMenu_autofire % 4], mainMenu_autofireMode ? "Auto" : "Hold", dz_buf);
    py += 26.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.82f, "Shortcuts: (-) Keyboard  |  (+) Quick Menu");

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Setting:", titles[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Value:", vals[*selected_item], SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Toggle", SWITCH_GLYPH_DPAD, "Change", SWITCH_GLYPH_B, "Back");
}

static bool vita_savestate_file_exists(const char *path)
{
    if (!path || path[0] == '\0') return false;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    fclose(file);
    return true;
}

static const char *vita_get_active_game_path(void)
{
    if (cdrom_is_cd32_mode() && current_cd_image[0] != '\0') return current_cd_image;
    if (uae4all_image_file0[0] != '\0') return uae4all_image_file0;
    if (mainMenu_bootHD == 2) {
        if (uae4all_hard_file0[0] != '\0') return uae4all_hard_file0;
        if (uae4all_hard_file1[0] != '\0') return uae4all_hard_file1;
        if (uae4all_hard_file2[0] != '\0') return uae4all_hard_file2;
        if (uae4all_hard_file3[0] != '\0') return uae4all_hard_file3;
    }
    if (mainMenu_bootHD == 1 && uae4all_hard_dir[0] != '\0') return uae4all_hard_dir;
    if (uae4all_image_file1[0] != '\0') return uae4all_image_file1;
    if (uae4all_image_file2[0] != '\0') return uae4all_image_file2;
    if (uae4all_image_file3[0] != '\0') return uae4all_image_file3;
    return "";
}

static void vita_get_game_label(char *destination, size_t destination_size)
{
    if (!destination || destination_size == 0) return;
    const char *path = vita_get_active_game_path();
    const char *name = get_filename_only(path);
    strncpy(destination, name, destination_size - 1);
    destination[destination_size - 1] = '\0';
    char *extension = strrchr(destination, '.');
    if (extension && extension != destination)
        *extension = '\0';
    if (destination[0] == '\0')
        strncpy(destination, "No game loaded", destination_size - 1);
    destination[destination_size - 1] = '\0';
}

static void vita_get_savestate_paths(int slot, char *state_path, char *thumb_path)
{
    int old_slot = saveMenu_n_savestate;
    saveMenu_n_savestate = slot;
    make_savestate_filenames(state_path, thumb_path);
    saveMenu_n_savestate = old_slot;
}

void switch_view_savestates(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 12;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_SAVESTATES, input, selected_item, total_items, 4, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_SYSTEM_HUB);
        return;
    }

    int slot_idx = (*selected_item > 0) ? (*selected_item - 1) : 0;
    int active_slot = (slot_idx < 10) ? (slot_idx + 1) : 0;

    static SDL_Surface *s_slot_thumbs[11] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
    static char s_slot_thumb_paths[11][256] = { {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0} };

    if (activate && *selected_item >= 1) {
        if (emulating) {
            saveMenu_n_savestate = active_slot;
            make_savestate_filenames(savestate_filename, screenshot_filename);
            savestate_state = STATE_DOSAVE;
            switch_show_message_box("Save State", "Save queued. The state will be written when the game resumes.", "Resume (A)");
            mainMenu_case = MAIN_MENU_CASE_RUN;
            return;
        } else {
            switch_show_message_box("Savestate Notice", "Launch a game before saving state.", "OK (A)");
        }
    }

    if ((input->pressed & SWITCH_BTN_X) && *selected_item >= 1) {
        if (emulating) {
            saveMenu_n_savestate = active_slot;
            make_savestate_filenames(savestate_filename, screenshot_filename);
            if (!vita_savestate_file_exists(savestate_filename)) {
                switch_show_message_box("Load State", "No save state exists in this slot.", "OK (A)");
            } else {
                savestate_state = STATE_DORESTORE;
                switch_show_message_box("Load State", "State queued. It will be restored when the game resumes.", "Resume (A)");
                mainMenu_case = MAIN_MENU_CASE_RUN;
                return;
            }
        } else {
            switch_show_message_box("Savestate Notice", "Launch a game before loading state.", "OK (A)");
        }
    }

    if ((input->pressed & SWITCH_BTN_Y) && *selected_item >= 1) {
        char state_path[256], thumb_path[256];
        vita_get_savestate_paths(active_slot, state_path, thumb_path);
        if (!vita_savestate_file_exists(state_path)) {
            switch_show_message_box("Export State", "No save state found in this slot to export.", "OK (A)");
        } else {
            char *exp_name = kbdswitch_get_str((char*)"Enter savestate export name:", "", 64, 0);
            if (exp_name && exp_name[0] != '\0') {
                char out_asf[300], out_png[300];
                snprintf(out_asf, sizeof(out_asf), "%s%s.asf", SAVE_PREFIX, exp_name);
                snprintf(out_png, sizeof(out_png), "%s%s.png", SAVE_PREFIX, exp_name);
                vita_copy_file(state_path, out_asf);
                if (vita_savestate_file_exists(thumb_path))
                    vita_copy_file(thumb_path, out_png);
                switch_show_message_box("Export Complete", "Save state and preview exported to ./saves/", "OK (A)");
            }
        }
    }

    if ((input->pressed & SWITCH_BTN_MINUS) && *selected_item >= 1) {
        char import_path[512];
        import_path[0] = '\0';
        int res = switch_gui_run_browser(import_path, SAVE_PREFIX, 10);
        if (res == 1 && import_path[0] != '\0') {
            char state_path[256], thumb_path[256];
            vita_get_savestate_paths(active_slot, state_path, thumb_path);
            vita_copy_file(import_path, state_path);
            char import_thumb[512];
            strncpy(import_thumb, import_path, sizeof(import_thumb) - 1);
            import_thumb[sizeof(import_thumb) - 1] = '\0';
            char *dot = strrchr(import_thumb, '.');
            if (dot) strcpy(dot, ".png");
            else strcat(import_thumb, ".png");
            if (vita_savestate_file_exists(import_thumb))
                vita_copy_file(import_thumb, thumb_path);
            if (s_slot_thumbs[slot_idx]) { SDL_FreeSurface(s_slot_thumbs[slot_idx]); s_slot_thumbs[slot_idx] = NULL; }
            s_slot_thumb_paths[slot_idx][0] = '\0';
            switch_show_message_box("Import Complete", "Save state imported cleanly into this slot.", "OK (A)");
        }
    }

    if ((input->pressed & SWITCH_BTN_ZL) && *selected_item >= 1) {
        char state_path[256], thumb_path[256];
        vita_get_savestate_paths(active_slot, state_path, thumb_path);
        if (!vita_savestate_file_exists(state_path)) {
            switch_show_message_box("Delete State", "No save state exists in this slot to delete.", "OK (A)");
        } else if (switch_show_confirm_box("Delete Save State", "Delete save state and thumbnail for this slot?", "Delete", "Cancel")) {
            remove(state_path);
            if (vita_savestate_file_exists(thumb_path)) remove(thumb_path);
            if (s_slot_thumbs[slot_idx]) { SDL_FreeSurface(s_slot_thumbs[slot_idx]); s_slot_thumbs[slot_idx] = NULL; }
            s_slot_thumb_paths[slot_idx][0] = '\0';
            switch_show_message_box("State Deleted", "Save state deleted successfully.", "OK (A)");
        }
    }

    char game_lbl[128];
    if (mainMenu_whdload_game[0] != '\0') {
        strncpy(game_lbl, mainMenu_whdload_game, sizeof(game_lbl) - 1);
        game_lbl[sizeof(game_lbl) - 1] = '\0';
    } else {
        vita_get_game_label(game_lbl, sizeof(game_lbl));
    }

    char labels[12][64];
    bool saved_arr[11];
    strcpy(labels[0], "< Back to Hub");
    for (int s = 0; s < 11; s++) {
        int sn = (s < 10) ? (s + 1) : 0;
        char sp[256], tp[256];
        vita_get_savestate_paths(sn, sp, tp);
        saved_arr[s] = vita_savestate_file_exists(sp);
        if (sn == 0) snprintf(labels[1 + s], sizeof(labels[1 + s]), "Auto Savestate (Slot 0)");
        else snprintf(labels[1 + s], sizeof(labels[1 + s]), "Savestate Slot %d", sn);
    }

    switch_draw_vision_frame("SAVES");
    int scr = s_scroll_offset[SWITCH_SCREEN_SAVESTATES];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        const char *tag = (i == 0) ? "BACK" : (saved_arr[i - 1] ? "SAVED" : "--");
        switch_draw_vision_row(slot, labels[i], tag, *selected_item == i, i == 0, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);

    char cur_sp[256], cur_tp[256];
    vita_get_savestate_paths(active_slot, cur_sp, cur_tp);
    bool cur_saved = (*selected_item >= 1) && vita_savestate_file_exists(cur_sp);

    if (*selected_item >= 1 && cur_saved && cur_tp[0] != '\0' &&
        (s_slot_thumb_paths[slot_idx][0] == '\0' || strcmp(s_slot_thumb_paths[slot_idx], cur_tp) != 0)) {
        if (s_slot_thumbs[slot_idx]) { SDL_FreeSurface(s_slot_thumbs[slot_idx]); s_slot_thumbs[slot_idx] = NULL; }
        strncpy(s_slot_thumb_paths[slot_idx], cur_tp, 255);
        s_slot_thumb_paths[slot_idx][255] = '\0';
        FILE *tf = fopen(cur_tp, "rb");
        if (tf) {
            fclose(tf);
            SDL_Surface *raw = IMG_Load(cur_tp);
            if (raw) {
                s_slot_thumbs[slot_idx] = switch_prescale_surface(raw, SWITCH_PREVIEW_W - 12.0f, SWITCH_PREVIEW_H - 12.0f);
                SDL_FreeSurface(raw);
            }
        }
    } else if (*selected_item >= 1 && !cur_saved) {
        if (s_slot_thumbs[slot_idx]) { SDL_FreeSurface(s_slot_thumbs[slot_idx]); s_slot_thumbs[slot_idx] = NULL; }
        s_slot_thumb_paths[slot_idx][0] = '\0';
    }

    char slot_b[16];
    snprintf(slot_b, sizeof(slot_b), "S%d", active_slot);
    switch_draw_vision_side_panel(sysinfo, "SAVES", slot_b, cur_saved ? "SAVED" : "EMPTY", NULL, cur_saved);

    switch_draw_preview_panel_box(NULL);
    if (*selected_item >= 1 && cur_saved && s_slot_thumbs[slot_idx]) {
        SDL_Surface *ts = s_slot_thumbs[slot_idx];
        int dx = (int)(SWITCH_PREVIEW_X + (SWITCH_PREVIEW_W - (float)ts->w) * 0.5f);
        int dy = (int)(SWITCH_PREVIEW_Y + (SWITCH_PREVIEW_H - (float)ts->h) * 0.5f);
        SDL_Rect dst_r = { (Sint16)dx, (Sint16)dy, (Uint16)ts->w, (Uint16)ts->h };
        SDL_BlitSurface(ts, NULL, prSDLScreen, &dst_r);
    } else {
        switch_draw_boing_ball_icon(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 96.0f, 36.0f, 0.0f);
        switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 156.0f,
            cur_saved ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_TEXT_DIM, 0.96f,
            (*selected_item == 0) ? "SAVESTATE SLOTS (11)" : (cur_saved ? "STATE SAVED (NO PREVIEW)" : "EMPTY SAVESTATE SLOT"));
        switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 186.0f,
            SWITCH_COLOR_TEXT_MUTED, 0.80f, game_lbl);
    }

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Slot:", labels[*selected_item], SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Game:", game_lbl, SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "State:", *selected_item == 0 ? "Select a slot" : (cur_saved ? cur_sp : "Empty"),
        cur_saved ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_TEXT_MUTED);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 80.0f, "More:", "Y: Export  |  (-): Import  |  ZL: Delete", SWITCH_COLOR_AMIGA_ORANGE);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Save State", SWITCH_GLYPH_X, "Load State", SWITCH_GLYPH_B, "Hub");
}

bool switch_gui_is_ftp_active(void)
{
    return s_ftp_modal_active || (switch_gui_get_screen() == SWITCH_SCREEN_FTP);
}

void switch_gui_stop_ftp(void)
{
    if (s_ftp_modal_active || switch_ftp_is_running()) {
        switch_ftp_stop();
        s_ftp_modal_active = false;
        s_ftp_modal_frames = 0;
    }
}

void switch_view_ftp(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    const int total_items = 2;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_FTP, input, selected_item, total_items, 2, &activate, &lr_dir, &back_btn);

    s_ftp_modal_frames++;
    if (strcmp(s_switch_ftp_ip, "127.0.0.1") == 0 || strcmp(s_switch_ftp_ip, "0.0.0.0") == 0) {
        if ((s_ftp_modal_frames % 30) == 1)
            switch_ftp_refresh_ip();
    }

    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_stop_ftp();
        switch_gui_set_screen(s_ftp_parent_screen);
        return;
    }

    if (activate && *selected_item == 1) {
        if (switch_ftp_is_running()) {
            switch_gui_stop_ftp();
        } else if (switch_ftp_start() != 0) {
            switch_show_message_box("FTP Error", "Unable to start FTP server. Check Switch Wi-Fi.", "OK (A)");
        } else {
            s_ftp_modal_active = true;
            s_ftp_modal_frames = 0;
        }
    }

    char ip[64] = "0.0.0.0";
    bool up = (switch_ftp_is_running() != 0);
    if (up) switch_ftp_get_ip(ip, sizeof(ip));
    int port = switch_ftp_get_port();
    bool valid_ip = up && (strcmp(ip, "127.0.0.1") != 0 && strcmp(ip, "0.0.0.0") != 0 && ip[0] != '\0');
    int clients = switch_ftp_get_client_count();

    char url[96];
    if (valid_ip) snprintf(url, sizeof(url), "ftp://%s:%d/", ip, port);
    else if (up) snprintf(url, sizeof(url), "Waiting for Wi-Fi IP (Port %d)...", port);
    else strcpy(url, "Server Inactive");

    switch_draw_vision_frame("FTP");
    switch_draw_vision_row(0, "< Back & Stop FTP", "BACK", *selected_item == 0, true, false);
    switch_draw_vision_row(1, up ? "Stop FTP Server" : "Start FTP Server", up ? "LIVE" : "OFF", *selected_item == 1, false, up);
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "FTP", up ? "LIVE" : "OFF", "WIFI", NULL, up);

    switch_draw_preview_panel_box("WIRELESS FILE TRANSFER");
    switch_draw_boing_ball_icon(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 96.0f, 34.0f, 0.0f);
    switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 156.0f,
        valid_ip ? SWITCH_COLOR_SUCCESS : (up ? SWITCH_COLOR_AMIGA_ORANGE : SWITCH_COLOR_TEXT_DIM), 1.02f, url);
    switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 190.0f,
        SWITCH_COLOR_TEXT_MUTED, 0.80f, "Transfer ROMs, WHDLoad packages & covers over Wi-Fi");

    char cli_buf[48];
    snprintf(cli_buf, sizeof(cli_buf), "%d connected", clients);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Address:", url, up ? SWITCH_COLOR_CYAN_BRIGHT : SWITCH_COLOR_TEXT_MUTED);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Login:", "Anonymous (FileZilla / WinSCP)", SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "Clients:", cli_buf, SWITCH_COLOR_TEXT_MUTED);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 80.0f, "Root Dir:", (launchDir[0] != '\0') ? launchDir : "./", SWITCH_COLOR_TEXT_FOLDER);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, up ? "Stop Server" : "Start Server", SWITCH_GLYPH_B, "Stop & Back", SWITCH_GLYPH_B, "");
}

static const char *switch_conf_browse_dir(void)
{
    static char primary[320];
    const char *base_dir = (launchDir[0] != '\0') ? launchDir : ".";
    snprintf(primary, sizeof(primary), "%s/conf", base_dir);
    mkdir(primary, 0777);
    DIR *d = opendir(primary);
    if (d) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            if (ent->d_name[0] != '.') {
                closedir(d);
                return primary;
            }
        }
        closedir(d);
    }
    DIR *d2 = opendir("./data/conf");
    if (d2) {
        closedir(d2);
        return "./data/conf";
    }
    return primary;
}

void switch_view_system(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo)
{
    static const struct {
        const char *title;
        const char *tag;
        const char *desc;
        bool is_dir;
    } tools[14] = {
        { "< Back to Hub",             "BACK", "Return to System Hub", true },
        { "Save Game Configuration",   "SAVE", "Save current media configuration in ./conf/", false },
        { "Save Configuration As...",  "SAVE", "Save current configuration with a custom filename", false },
        { "Load Configuration...",     "LOAD", "Browse and load .conf files from ./conf/", true },
        { "Save Default Config",       "CONF", "Write current setup to uaeconfig.conf", false },
        { "Load Default Config",       "CONF", "Reload default settings from uaeconfig.conf", false },
        { "Restore Factory Defaults",  "RST",  "Reset all emulator parameters to defaults", false },
        { "Auto-Save on Exit",         "AUTO", "Automatically save state when quitting emulator", false },
        { "Auto-Scan Library on Boot", "SCAN", "Scan ROMs and WHDLoad automatically at boot", false },
        { "Reboot Amiga Emulation",    "RUN",  "Hard reset virtual Amiga hardware", false },
        { "Take Screenshot",           "SHOT", "Save next emulated frame to ./screenshots/", false },
        { "Save Screen as Boxart",     "FAV",  "Save next emulated frame straight into ./data/covers/", false },
        { "FTP File Transfer...",      "FTP",  "Start wireless FTP server on port 5000", true },
        { "About AmigaNexus",          "INFO", "Version, credits, UAE4ALL authors and tribute", false }
    };

    const int total_items = 14;
    int activate = 0, lr_dir = 0, back_btn = 0;
    switch_handle_list_nav(SWITCH_SCREEN_SYSTEM, input, selected_item, total_items, 6, &activate, &lr_dir, &back_btn);
    if (back_btn || (activate && *selected_item == 0)) {
        switch_gui_set_screen(SWITCH_SCREEN_ADVANCED);
        return;
    }

    if (lr_dir != 0) {
        if (*selected_item == 7) mainMenu_autosave = 1 - mainMenu_autosave;
        else if (*selected_item == 8) { mainMenu_libraryAutoScan = 1 - mainMenu_libraryAutoScan; saveconfig(1); }
    }

    if (activate) {
        switch (*selected_item) {
            case 1: {
                int saved = 0;
                if (mainMenu_whdload_game[0] != '\0' || mainMenu_bootHD > 0) saved = saveconfig(2);
                else if (cdrom_is_inserted || current_cd_image[0] != '\0') saved = saveconfig(6);
                else if (uae4all_image_file0[0] != '\0') saved = saveconfig(0);
                else saved = saveconfig(1);
                saveconfig(1);
                switch_show_message_box(saved ? "Config Saved" : "Save Warning",
                    saved ? "Configuration saved to ./conf/ for current game." : "General settings updated, but per-game config failed.", "OK (A)");
                break;
            }
            case 2: {
                char conf_name[100] = "";
                kbdswitch_get((char*)"Enter config name:", "", sizeof(conf_name) - 1, 0, conf_name);
                if (conf_name[0] != '\0') {
                    config_save_as_name = conf_name;
                    int res = saveconfig(4);
                    config_save_as_name = NULL;
                    if (res == 1)
                        switch_show_message_box("Config Saved", "Configuration saved cleanly inside ./conf/.", "OK (A)");
                }
                break;
            }
            case 3: {
                char load_path[512];
                load_path[0] = '\0';
                if (switch_gui_run_browser(load_path, switch_conf_browse_dir(), 9) == 1 && load_path[0] != '\0') {
                    strncpy(config_load_filename, load_path, sizeof(config_load_filename) - 1);
                    config_load_filename[sizeof(config_load_filename) - 1] = '\0';
                    loadconfig(5);
                    switch_set_kickstart(kickstart, 1);
                    bReloadKickstart = 1;
                    UpdateChipsetSettings(); UpdateCPUModelSettings(); UpdateMemorySettings();
                    getChanges(); check_all_prefs(); gui_update();
                    switch_show_message_box("Config Loaded", "Configuration loaded and applied.", "OK (A)");
                }
                break;
            }
            case 4:
                saveconfig(1);
                switch_show_message_box("Default Saved", "Configuration saved as ./conf/uaeconfig.conf.", "OK (A)");
                break;
            case 5:
                config_load_filename[0] = '\0';
                switch_reset_config_preserved();
                loadconfig(1);
                switch_set_kickstart(kickstart, 1);
                bReloadKickstart = 1;
                UpdateChipsetSettings(); UpdateCPUModelSettings(); UpdateMemorySettings();
                getChanges(); check_all_prefs(); gui_update();
                switch_show_message_box("Default Loaded", "Default configuration reloaded from ./conf/uaeconfig.conf.", "OK (A)");
                break;
            case 6:
                if (switch_show_confirm_box("Reset Settings", "Restore default settings for all parameters?", "Yes", "No")) {
                    config_load_filename[0] = '\0';
                    switch_reset_config_preserved();
                    SetDefaultMenuSettings(1);
                    int ks_ok = switch_set_kickstart(kickstart, 1);
                    bReloadKickstart = 1;
                    UpdateChipsetSettings(); UpdateCPUModelSettings(); UpdateMemorySettings();
                    getChanges(); check_all_prefs(); gui_update();
                    switch_show_message_box("Settings Reset",
                        ks_ok ? "Default settings restored." : "Defaults restored, but default Kickstart ROM is missing.", "OK (A)");
                }
                break;
            case 7: mainMenu_autosave = 1 - mainMenu_autosave; break;
            case 8: mainMenu_libraryAutoScan = 1 - mainMenu_libraryAutoScan; saveconfig(1); break;
            case 9: mainMenu_case = MAIN_MENU_CASE_RESET; return;
            case 10:
                if (emulating) { vita_screenshot_request = 1; mainMenu_case = MAIN_MENU_CASE_RUN; return; }
                else switch_show_message_box("Screenshot", "Launch a game before taking a screenshot.", "OK (A)");
                break;
            case 11:
                if (emulating) { vita_cover_shot_request = 1; mainMenu_case = MAIN_MENU_CASE_RUN; return; }
                else switch_show_message_box("Boxart Shot", "Launch a game before capturing its frame as Boxart.", "OK (A)");
                break;
            case 12:
                if (switch_ftp_start() == 0) {
                    s_ftp_parent_screen = SWITCH_SCREEN_SYSTEM;
                    s_ftp_modal_active = true;
                    s_ftp_modal_frames = 0;
                    switch_gui_set_screen(SWITCH_SCREEN_FTP);
                } else {
                    switch_show_message_box("FTP Error", "Unable to start FTP server. Check Wi-Fi.", "OK (A)");
                }
                return;
            case 13:
                switch_show_about_box();
                break;
        }
    }

    switch_draw_vision_frame("TOOLS");
    int scr = s_scroll_offset[SWITCH_SCREEN_SYSTEM];
    for (int slot = 0; slot < SWITCH_VISION_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        const char *tag = tools[i].tag;
        if (i == 7) tag = mainMenu_autosave ? "ON" : "OFF";
        else if (i == 8) tag = mainMenu_libraryAutoScan ? "ON" : "OFF";
        switch_draw_vision_row(slot, tools[i].title, tag, *selected_item == i, tools[i].is_dir, false);
    }
    switch_draw_vision_scrollbar(*selected_item, total_items, SWITCH_VISION_ROWS);
    switch_draw_vision_side_panel(sysinfo, "TOOLS", "SYS", emulating ? "LIVE" : "IDLE", NULL, false);

    switch_draw_preview_panel_box("CONFIGS & SYSTEM UTILITIES");
    float px = SWITCH_PREVIEW_X + 16.0f;
    float py = SWITCH_PREVIEW_Y + 46.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_CYAN_BRIGHT, 0.85f, "Auto-Save: %s  |  Auto-Scan: %s",
        mainMenu_autosave ? "ON" : "OFF", mainMenu_libraryAutoScan ? "ON" : "OFF");
    py += 28.0f;
    switch_draw_textf(px, py, SWITCH_COLOR_TEXT_WHITE, 0.82f, "Config Folder: %s/conf/",
        (launchDir[0] != '\0') ? launchDir : ".");
    py += 26.0f;
    switch_draw_text(px, py, SWITCH_COLOR_TEXT_MUTED, 0.80f, "Saves & Thumbnails: ./saves/   |   Covers: ./data/covers/");
    py += 26.0f;
    switch_draw_text(px, py, SWITCH_COLOR_AMIGA_ORANGE, 0.80f, "Screenshots: ./screenshots/");

    switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Tool:", tools[*selected_item].title, SWITCH_COLOR_TEXT_WHITE);
    switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Detail:", tools[*selected_item].desc, SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_info_hints_3(SWITCH_GLYPH_A, "Execute", SWITCH_GLYPH_B, "Hub", SWITCH_GLYPH_PLUS, "Boot Amiga");
}

void switch_render_active_screen(SwitchInputState *input, const SwitchSystemInfo *sysinfo, int *selected_item)
{
    SwitchMenuScreen scr = switch_gui_get_screen();
    switch (scr) {
    case SWITCH_SCREEN_LIBRARY:      switch_view_library_vision(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_SYSTEM_HUB:   switch_view_system_hub(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_MEDIA:        switch_view_media(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_ADVANCED:     switch_view_advanced(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_PRESETS:      switch_view_presets(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_FLOPPY:       switch_view_floppy(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_HARD_DISK:    switch_view_hard_disk(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_HDF_MANAGER:  switch_view_hdf_manager(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_HDF_CREATE:   switch_view_hdf_create(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_WHDLOAD:      switch_view_whdload(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_CD32:         switch_view_cd32(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_HARDWARE:     switch_view_hardware(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_DISPLAY:      switch_view_display(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_CONTROLS:     switch_view_controls(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_CUSTOM_REMAP: switch_view_custom_remap(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_SAVESTATES:   switch_view_savestates(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_SYSTEM:       switch_view_system(input, selected_item, sysinfo); break;
    case SWITCH_SCREEN_FTP:          switch_view_ftp(input, selected_item, sysinfo); break;
    default:                         switch_view_library_vision(input, selected_item, sysinfo); break;
    }
}

bool switch_view_has_active_modal(SwitchMenuScreen scr)
{
    if (s_ftp_modal_active || scr == SWITCH_SCREEN_FTP) return true;
    if (scr == SWITCH_SCREEN_CONTROLS && s_mouse_modal_open) return true;
    return false;
}

#endif


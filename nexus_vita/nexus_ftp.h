#ifndef NEXUS_FTP_H
#define NEXUS_FTP_H

#ifdef __cplusplus
extern "C" {
#endif

int nexus_ftp_start(void);
void nexus_ftp_stop(void);
int nexus_ftp_is_running(void);
const char *nexus_ftp_ip(void);
unsigned short nexus_ftp_port(void);
const char *nexus_ftp_status(void);

#ifdef __cplusplus
}
#endif

#endif

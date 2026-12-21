#ifndef NEXUS_COMPAT_H
#define NEXUS_COMPAT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void nexus_delay_ms(uint32_t ms);
uint32_t nexus_get_ticks_ms(void);
uint32_t nexus_get_time_us(void);
int nexus_net_ensure_init(void);

#ifdef __cplusplus
}
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#endif

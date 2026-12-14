/**
 * IEC 62056-47 TCP/UDP WRAPPER header
 *
 * CSM_WRAPPER_STANDARD : version | source wPort | destination wPort | length
 * CSM_WRAPPER_LEGACY   : version | length | source wPort | destination wPort
 *
 * This software may be modified and distributed under the terms of the MIT license.
 */
#ifndef CSM_WRAPPER_H
#define CSM_WRAPPER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define CSM_WRAPPER_HEADER_SIZE 8U
#define CSM_WRAPPER_VERSION     0x0001U

typedef enum
{
    CSM_WRAPPER_STANDARD = 0,
    CSM_WRAPPER_LEGACY   = 1
} csm_wrapper_layout;

typedef struct
{
    uint16_t version;
    uint16_t src_wport;
    uint16_t dst_wport;
    uint16_t length;
} csm_wrapper_header;

void csm_wrapper_encode(csm_wrapper_layout layout, uint8_t *hdr, uint16_t src_wport,
                        uint16_t dst_wport, uint16_t length);
int  csm_wrapper_decode(csm_wrapper_layout layout, const uint8_t *hdr, csm_wrapper_header *out);

#ifdef __cplusplus
}
#endif

#endif

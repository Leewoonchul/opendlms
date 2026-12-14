/**
 * IEC 62056-47 WRAPPER header
 *
 * This software may be modified and distributed under the terms of the MIT license.
 */
#include "csm_wrapper.h"

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

void csm_wrapper_encode(csm_wrapper_layout layout, uint8_t *hdr, uint16_t src_wport,
                        uint16_t dst_wport, uint16_t length)
{
    put16(&hdr[0], CSM_WRAPPER_VERSION);
    if (layout == CSM_WRAPPER_LEGACY) {
        put16(&hdr[2], length);
        put16(&hdr[4], src_wport);
        put16(&hdr[6], dst_wport);
    } else {
        put16(&hdr[2], src_wport);
        put16(&hdr[4], dst_wport);
        put16(&hdr[6], length);
    }
}

int csm_wrapper_decode(csm_wrapper_layout layout, const uint8_t *hdr, csm_wrapper_header *out)
{
    out->version = get16(&hdr[0]);
    if (layout == CSM_WRAPPER_LEGACY) {
        out->length    = get16(&hdr[2]);
        out->src_wport = get16(&hdr[4]);
        out->dst_wport = get16(&hdr[6]);
    } else {
        out->src_wport = get16(&hdr[2]);
        out->dst_wport = get16(&hdr[4]);
        out->length    = get16(&hdr[6]);
    }
    return (out->version == CSM_WRAPPER_VERSION) ? 0 : -1;
}

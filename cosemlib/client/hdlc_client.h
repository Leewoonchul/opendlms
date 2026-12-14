/**
 * HDLC client link layer (IEC 62056-46): SNRM/UA, I-frame with LLC,
 * N(S)/N(R) sequencing and reassembly of segmented responses via RR.
 *
 * Pure functions: the caller does the byte I/O.
 *
 * This software may be modified and distributed under the terms of the MIT license.
 */
#ifndef HDLC_CLIENT_H
#define HDLC_CLIENT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "hdlc.h"

#define HDLC_CLIENT_LLC_LEN     3U
#define HDLC_CLIENT_OVERHEAD    16U

#define HDLC_RX_DONE            1
#define HDLC_RX_MORE            2
#define HDLC_RX_IGNORED         3
#define HDLC_RX_REJECT          (-20)
#define HDLC_RX_UNEXPECTED      (-21)
#define HDLC_RX_OVERFLOW        (-22)
#define HDLC_RX_BAD_LLC         (-23)

typedef struct
{
    hdlc_t   hdlc;
    uint8_t  ns;
    uint8_t  nr;
    uint8_t  last_type;
    uint8_t  in_segment;
    uint8_t  segments;
    uint32_t acc_len;
} hdlc_client_t;

typedef struct
{
    uint8_t  *buf;
    uint32_t  max;
    uint32_t  len;
    int       expect;
} hdlc_collector_t;

void hdlc_collector_init(hdlc_collector_t *col, uint8_t *buf, uint32_t max);
int  hdlc_collector_push(hdlc_collector_t *col, const uint8_t *data, uint32_t n, uint32_t *used);
uint32_t hdlc_collector_need(const hdlc_collector_t *col);

void hdlc_client_init(hdlc_client_t *c, uint16_t client_addr, uint16_t logical_device,
                      uint16_t phy_address, uint8_t addr_len);

int hdlc_frame_length(const uint8_t *buf, uint32_t len);

int hdlc_client_encode_snrm(hdlc_client_t *c, uint8_t *buf, uint16_t size, uint16_t max_info);
int hdlc_client_encode_disc(hdlc_client_t *c, uint8_t *buf, uint16_t size);
int hdlc_client_encode_rr(hdlc_client_t *c, uint8_t *buf, uint16_t size);
int hdlc_client_encode_apdu(hdlc_client_t *c, uint8_t *buf, uint16_t size,
                            const uint8_t *apdu, uint16_t apdu_len, int retransmit);

int hdlc_client_decode_ua(hdlc_client_t *c, const uint8_t *frame, uint16_t len);

int hdlc_client_rx(hdlc_client_t *c, const uint8_t *frame, uint16_t len,
                   uint8_t *apdu, uint32_t apdu_max, uint32_t *apdu_len,
                   uint8_t *rr, uint16_t rr_size, int *rr_len);

void hdlc_client_rx_reset(hdlc_client_t *c);

#ifdef __cplusplus
}
#endif

#endif

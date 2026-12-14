/**
 * HDLC client link layer (IEC 62056-46)
 *
 * This software may be modified and distributed under the terms of the MIT license.
 */
#include <string.h>
#include "hdlc_client.h"

#define CTRL_SNRM   0x93U
#define CTRL_DISC   0x53U

static const uint8_t llc_cmd[HDLC_CLIENT_LLC_LEN] = { 0xE6U, 0xE6U, 0x00U };
static const uint8_t llc_rsp[HDLC_CLIENT_LLC_LEN] = { 0xE6U, 0xE7U, 0x00U };

void hdlc_client_init(hdlc_client_t *c, uint16_t client_addr, uint16_t logical_device,
                      uint16_t phy_address, uint8_t addr_len)
{
    memset(c, 0, sizeof(*c));
    hdlc_init(&c->hdlc);
    c->hdlc.sender         = HDLC_CLIENT;
    c->hdlc.client_addr    = client_addr;
    c->hdlc.logical_device = logical_device;
    c->hdlc.phy_address    = phy_address;
    c->hdlc.addr_len       = addr_len;
}

int hdlc_frame_length(const uint8_t *buf, uint32_t len)
{
    if (len < 3U) {
        return 0;
    }
    if ((buf[0] != 0x7EU) || ((buf[1] & 0xF0U) != 0xA0U)) {
        return -1;
    }
    int flen = (int)((((uint32_t)buf[1] & 0x07U) << 8) | buf[2]);
    if (flen < 5) {
        return -1;
    }
    return flen + 2;
}

void hdlc_collector_init(hdlc_collector_t *col, uint8_t *buf, uint32_t max)
{
    col->buf = buf;
    col->max = max;
    col->len = 0U;
    col->expect = 0;
}

uint32_t hdlc_collector_need(const hdlc_collector_t *col)
{
    if (col->expect > 0) {
        return (uint32_t)col->expect - col->len;
    }
    return (col->len < 3U) ? (3U - col->len) : 1U;
}

int hdlc_collector_push(hdlc_collector_t *col, const uint8_t *data, uint32_t n, uint32_t *used)
{
    uint32_t i = 0U;
    int ret = 0;
    while ((i < n) && (ret == 0)) {
        uint8_t b = data[i++];
        if (col->len == 0U) {
            if (b == 0x7EU) {
                col->buf[col->len++] = b;
            }
            continue;
        }
        if ((col->len == 1U) && (b == 0x7EU)) {
            continue;
        }
        col->buf[col->len++] = b;
        if (col->len == 3U) {
            int fl = hdlc_frame_length(col->buf, col->len);
            if ((fl <= 0) || ((uint32_t)fl > col->max)) {
                col->len = 0U;
                ret = -1;
            } else {
                col->expect = fl;
            }
        } else if ((col->expect > 0) && (col->len == (uint32_t)col->expect)) {
            if (b != 0x7EU) {
                ret = -1;
            } else {
                ret = col->expect;
            }
            col->len = 0U;
            col->expect = 0;
        }
    }
    if (used != NULL) {
        *used = i;
    }
    return ret;
}

static int frame_room(const hdlc_client_t *c, uint16_t data_len)
{
    return 3 + (int)c->hdlc.addr_len + 1 + 1 + (data_len ? (2 + (int)data_len) : 0) + 2 + 1;
}

static int encode(hdlc_client_t *c, uint8_t *buf, uint16_t size, uint8_t ctrl,
                  const uint8_t *data, uint16_t data_len)
{
    if (frame_room(c, data_len) > (int)size) {
        return -1;
    }
    c->hdlc.sender = HDLC_CLIENT;
    return hdlc_encode(&c->hdlc, buf, size, ctrl, data, data_len);
}

static int put_option(uint8_t *p, uint8_t tag, uint16_t value)
{
    int n = 0;
    p[n++] = tag;
    if (value > 0xFFU) {
        p[n++] = 2U;
        p[n++] = (uint8_t)(value >> 8);
        p[n++] = (uint8_t)value;
    } else {
        p[n++] = 1U;
        p[n++] = (uint8_t)value;
    }
    return n;
}

int hdlc_client_encode_snrm(hdlc_client_t *c, uint8_t *buf, uint16_t size, uint16_t max_info)
{
    c->hdlc.type = HDLC_PACKET_TYPE_SNRM;
    if (max_info == 0U) {
        if (frame_room(c, 21U) > (int)size) {
            return -1;
        }
        c->hdlc.sender = HDLC_CLIENT;
        return hdlc_encode_snrm(&c->hdlc, buf, size);
    }
    uint8_t nego[32];
    int n = 0;
    nego[n++] = 0x81U;
    nego[n++] = 0x80U;
    n++;
    n += put_option(&nego[n], 0x05U, max_info);
    n += put_option(&nego[n], 0x06U, max_info);
    const uint8_t win[] = { 0x07U, 0x04U, 0x00U, 0x00U, 0x00U, 0x01U,
                            0x08U, 0x04U, 0x00U, 0x00U, 0x00U, 0x01U };
    memcpy(&nego[n], win, sizeof(win));
    n += (int)sizeof(win);
    nego[2] = (uint8_t)(n - 3);
    return encode(c, buf, size, CTRL_SNRM, nego, (uint16_t)n);
}

int hdlc_client_encode_disc(hdlc_client_t *c, uint8_t *buf, uint16_t size)
{
    c->hdlc.type = HDLC_PACKET_TYPE_DISC;
    return encode(c, buf, size, CTRL_DISC, NULL, 0U);
}

int hdlc_client_encode_rr(hdlc_client_t *c, uint8_t *buf, uint16_t size)
{
    uint8_t ctrl = (uint8_t)(((c->nr & 0x07U) << 5) | 0x11U);
    c->hdlc.type = HDLC_PACKET_TYPE_RR;
    return encode(c, buf, size, ctrl, NULL, 0U);
}

int hdlc_client_encode_apdu(hdlc_client_t *c, uint8_t *buf, uint16_t size,
                            const uint8_t *apdu, uint16_t apdu_len, int retransmit)
{
    uint8_t info[2048];
    if ((uint32_t)apdu_len + HDLC_CLIENT_LLC_LEN > sizeof(info)) {
        return -1;
    }
    memcpy(info, llc_cmd, HDLC_CLIENT_LLC_LEN);
    memcpy(&info[HDLC_CLIENT_LLC_LEN], apdu, apdu_len);

    uint8_t ns = retransmit ? (uint8_t)((c->ns + 7U) & 0x07U) : c->ns;
    uint8_t ctrl = (uint8_t)((((c->nr & 0x07U) << 5) | ((ns & 0x07U) << 1) | 0x10U) & 0xFEU);
    c->hdlc.type = HDLC_PACKET_TYPE_I;
    int n = encode(c, buf, size, ctrl, info, (uint16_t)(apdu_len + HDLC_CLIENT_LLC_LEN));
    if ((n > 0) && !retransmit) {
        c->ns = (uint8_t)((c->ns + 1U) & 0x07U);
    }
    hdlc_client_rx_reset(c);
    return n;
}

static int decode_server_frame(hdlc_client_t *c, const uint8_t *frame, uint16_t len)
{
    c->hdlc.sender = HDLC_SERVER;
    int ret = hdlc_decode(&c->hdlc, frame, len);
    c->hdlc.sender = HDLC_CLIENT;
    c->last_type = c->hdlc.type;
    return ret;
}

int hdlc_client_decode_ua(hdlc_client_t *c, const uint8_t *frame, uint16_t len)
{
    c->hdlc.data_size = 0U;
    int ret = decode_server_frame(c, frame, len);
    if (ret != HDLC_OK) {
        return ret;
    }
    if (c->hdlc.type != HDLC_PACKET_TYPE_UA) {
        return HDLC_RX_UNEXPECTED;
    }
    if (c->hdlc.data_size > 0U) {
        (void)hdlc_decode_info_field(&c->hdlc, &frame[c->hdlc.data_index], c->hdlc.data_size);
    }
    c->ns = 0U;
    c->nr = 0U;
    c->hdlc.rrr = 0U;
    c->hdlc.sss = 0U;
    hdlc_client_rx_reset(c);
    return HDLC_OK;
}

void hdlc_client_rx_reset(hdlc_client_t *c)
{
    c->in_segment = 0U;
    c->segments = 0U;
    c->acc_len = 0U;
}

int hdlc_client_rx(hdlc_client_t *c, const uint8_t *frame, uint16_t len,
                   uint8_t *apdu, uint32_t apdu_max, uint32_t *apdu_len,
                   uint8_t *rr, uint16_t rr_size, int *rr_len)
{
    if (rr_len) {
        *rr_len = 0;
    }
    c->hdlc.data_size = 0U;
    int ret = decode_server_frame(c, frame, len);
    if (ret != HDLC_OK) {
        return ret;
    }

    if ((c->hdlc.type == HDLC_PACKET_TYPE_FRMR) || (c->hdlc.type == HDLC_PACKET_TYPE_DM)) {
        hdlc_client_rx_reset(c);
        return HDLC_RX_REJECT;
    }
    if (c->hdlc.type != HDLC_PACKET_TYPE_I) {
        return HDLC_RX_UNEXPECTED;
    }

    uint8_t server_ns = c->hdlc.sss;
    uint8_t segmented = c->hdlc.segmentation ? 1U : 0U;

    if (c->in_segment && (server_ns == (uint8_t)((c->nr + 7U) & 0x07U))) {
        if (rr && rr_len) {
            *rr_len = hdlc_client_encode_rr(c, rr, rr_size);
        }
        return HDLC_RX_IGNORED;
    }

    c->nr = (uint8_t)((server_ns + 1U) & 0x07U);

    if (c->acc_len + c->hdlc.data_size > apdu_max) {
        hdlc_client_rx_reset(c);
        return HDLC_RX_OVERFLOW;
    }
    memcpy(&apdu[c->acc_len], &frame[c->hdlc.data_index], c->hdlc.data_size);
    c->acc_len += c->hdlc.data_size;
    c->segments++;

    if (segmented) {
        c->in_segment = 1U;
        if (rr && rr_len) {
            *rr_len = hdlc_client_encode_rr(c, rr, rr_size);
        }
        return HDLC_RX_MORE;
    }

    uint32_t total = c->acc_len;
    hdlc_client_rx_reset(c);
    if ((total < HDLC_CLIENT_LLC_LEN) ||
        (memcmp(apdu, llc_rsp, 2U) != 0)) {
        return HDLC_RX_BAD_LLC;
    }
    memmove(apdu, &apdu[HDLC_CLIENT_LLC_LEN], total - HDLC_CLIENT_LLC_LEN);
    if (apdu_len) {
        *apdu_len = total - HDLC_CLIENT_LLC_LEN;
    }
    return HDLC_RX_DONE;
}

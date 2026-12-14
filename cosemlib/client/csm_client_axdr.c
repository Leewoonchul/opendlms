/**
 * A-XDR read helpers and client-side request helpers
 *
 * This software may be modified and distributed under the terms of the MIT license.
 */
#include <string.h>
#include "csm_client_axdr.h"
#include "csm_axdr_codec.h"
#include "csm_services.h"

int csm_axdr_ber_len(const uint8_t *p, uint32_t avail, uint32_t *len)
{
    if (avail < 1U) {
        return -1;
    }
    if (p[0] < 0x80U) {
        *len = p[0];
        return 1;
    }
    uint32_t n = p[0] & 0x7FU;
    if ((n == 0U) || (n > 4U) || (avail < n + 1U)) {
        return -1;
    }
    uint32_t v = 0U;
    for (uint32_t i = 0U; i < n; i++) {
        v = (v << 8) | p[1U + i];
    }
    *len = v;
    return (int)(n + 1U);
}

static int fixed_size(uint8_t tag)
{
    switch (tag) {
    case AXDR_TAG_NULL:         return 1;
    case AXDR_TAG_BOOLEAN:
    case AXDR_TAG_INTEGER8:
    case AXDR_TAG_UNSIGNED8:
    case AXDR_TAG_ENUM:         return 2;
    case AXDR_TAG_INTEGER16:
    case AXDR_TAG_UNSIGNED16:   return 3;
    case AXDR_TAG_INTEGER32:
    case AXDR_TAG_UNSIGNED32:
    case AXDR_TAG_FLOAT32:      return 5;
    case AXDR_TAG_INTEGER64:
    case AXDR_TAG_UNSIGNED64:
    case AXDR_TAG_FLOAT64:      return 9;
    case AXDR_TAG_DATETIME:     return 13;
    case 26U:                   return 6;
    case 27U:                   return 5;
    default:                    return 0;
    }
}

int csm_axdr_skip(const uint8_t *p, uint32_t avail)
{
    if (avail < 1U) {
        return -1;
    }
    int fs = fixed_size(p[0]);
    if (fs > 0) {
        return ((uint32_t)fs <= avail) ? fs : -1;
    }
    uint32_t cnt = 0U;
    int lb;
    uint32_t off;
    switch (p[0]) {
    case AXDR_TAG_OCTETSTRING:
    case AXDR_TAG_VISIBLESTRING:
    case AXDR_TAG_UTF8_STRING:
    case AXDR_TAG_BCD:
        lb = csm_axdr_ber_len(&p[1], avail - 1U, &cnt);
        if ((lb < 0) || (1U + (uint32_t)lb + cnt > avail)) {
            return -1;
        }
        return (int)(1U + (uint32_t)lb + cnt);
    case AXDR_TAG_BITSTRING:
        lb = csm_axdr_ber_len(&p[1], avail - 1U, &cnt);
        cnt = (cnt + 7U) / 8U;
        if ((lb < 0) || (1U + (uint32_t)lb + cnt > avail)) {
            return -1;
        }
        return (int)(1U + (uint32_t)lb + cnt);
    case AXDR_TAG_ARRAY:
    case AXDR_TAG_STRUCTURE:
        lb = csm_axdr_ber_len(&p[1], avail - 1U, &cnt);
        if (lb < 0) {
            return -1;
        }
        off = 1U + (uint32_t)lb;
        for (uint32_t i = 0U; i < cnt; i++) {
            int n = csm_axdr_skip(&p[off], avail - off);
            if (n < 0) {
                return -1;
            }
            off += (uint32_t)n;
        }
        return (int)off;
    default:
        return -1;
    }
}

static uint64_t be(const uint8_t *p, uint32_t n)
{
    uint64_t v = 0U;
    for (uint32_t i = 0U; i < n; i++) {
        v = (v << 8) | p[i];
    }
    return v;
}

int csm_axdr_read_uint(const uint8_t *p, uint32_t avail, uint64_t *val)
{
    int fs = (avail > 0U) ? fixed_size(p[0]) : 0;
    if ((fs <= 0) || ((uint32_t)fs > avail)) {
        return -1;
    }
    switch (p[0]) {
    case AXDR_TAG_UNSIGNED8:
    case AXDR_TAG_ENUM:
    case AXDR_TAG_UNSIGNED16:
    case AXDR_TAG_UNSIGNED32:
    case AXDR_TAG_UNSIGNED64:
    case AXDR_TAG_BOOLEAN:
        *val = be(&p[1], (uint32_t)fs - 1U);
        return fs;
    default:
        return -1;
    }
}

int csm_axdr_read_int(const uint8_t *p, uint32_t avail, int64_t *val)
{
    int fs = (avail > 0U) ? fixed_size(p[0]) : 0;
    if ((fs <= 0) || ((uint32_t)fs > avail)) {
        return -1;
    }
    switch (p[0]) {
    case AXDR_TAG_INTEGER8:  *val = (int8_t)p[1]; return fs;
    case AXDR_TAG_INTEGER16: *val = (int16_t)be(&p[1], 2U); return fs;
    case AXDR_TAG_INTEGER32: *val = (int32_t)be(&p[1], 4U); return fs;
    case AXDR_TAG_INTEGER64: *val = (int64_t)be(&p[1], 8U); return fs;
    default: {
        uint64_t u = 0U;
        int n = csm_axdr_read_uint(p, avail, &u);
        if (n > 0) {
            *val = (int64_t)u;
        }
        return n;
    }
    }
}

int csm_axdr_read_number(const uint8_t *p, uint32_t avail, double *val)
{
    if (avail < 1U) {
        return -1;
    }
    if ((p[0] == AXDR_TAG_FLOAT32) && (avail >= 5U)) {
        uint32_t bits = (uint32_t)be(&p[1], 4U);
        float f;
        memcpy(&f, &bits, sizeof(f));
        *val = (double)f;
        return 5;
    }
    if ((p[0] == AXDR_TAG_FLOAT64) && (avail >= 9U)) {
        uint64_t bits = be(&p[1], 8U);
        double d;
        memcpy(&d, &bits, sizeof(d));
        *val = d;
        return 9;
    }
    int64_t i = 0;
    int n = csm_axdr_read_int(p, avail, &i);
    if (n > 0) {
        if ((p[0] == AXDR_TAG_UNSIGNED64)) {
            *val = (double)(uint64_t)i;
        } else {
            *val = (double)i;
        }
    }
    return n;
}

int csm_axdr_read_string(const uint8_t *p, uint32_t avail, const uint8_t **data, uint32_t *len)
{
    if ((avail < 2U) || ((p[0] != AXDR_TAG_OCTETSTRING) && (p[0] != AXDR_TAG_VISIBLESTRING) &&
                         (p[0] != AXDR_TAG_UTF8_STRING))) {
        return -1;
    }
    uint32_t n = 0U;
    int lb = csm_axdr_ber_len(&p[1], avail - 1U, &n);
    if ((lb < 0) || (1U + (uint32_t)lb + n > avail)) {
        return -1;
    }
    *data = &p[1U + (uint32_t)lb];
    *len = n;
    return (int)(1U + (uint32_t)lb + n);
}

int csm_axdr_read_bytes(const uint8_t *p, uint32_t avail, const uint8_t **data, uint32_t *nbytes)
{
    if ((avail < 2U) || ((p[0] != AXDR_TAG_BITSTRING) && (p[0] != AXDR_TAG_OCTETSTRING))) {
        return -1;
    }
    uint32_t n = 0U;
    int lb = csm_axdr_ber_len(&p[1], avail - 1U, &n);
    if (lb < 0) {
        return -1;
    }
    if (p[0] == AXDR_TAG_BITSTRING) {
        n = (n + 7U) / 8U;
    }
    if (1U + (uint32_t)lb + n > avail) {
        return -1;
    }
    *data = &p[1U + (uint32_t)lb];
    *nbytes = n;
    return (int)(1U + (uint32_t)lb + n);
}

static void dt_from12(const uint8_t *d, csm_datetime_t *dt)
{
    dt->year       = (uint16_t)be(d, 2U);
    dt->month      = d[2];
    dt->day        = d[3];
    dt->wday       = d[4];
    dt->hour       = d[5];
    dt->min        = d[6];
    dt->sec        = d[7];
    dt->hundredths = d[8];
    dt->deviation  = (int16_t)be(&d[9], 2U);
    dt->status     = d[11];
}

int csm_axdr_read_datetime(const uint8_t *p, uint32_t avail, csm_datetime_t *dt)
{
    if ((avail >= 14U) && (p[0] == AXDR_TAG_OCTETSTRING) && (p[1] == 12U)) {
        dt_from12(&p[2], dt);
        return 14;
    }
    if ((avail >= 14U) && (p[0] == AXDR_TAG_DATETIME) && (p[1] == 12U)) {
        dt_from12(&p[2], dt);
        return 14;
    }
    if ((avail >= 13U) && (p[0] == AXDR_TAG_DATETIME)) {
        dt_from12(&p[1], dt);
        return 13;
    }
    return -1;
}

int csm_axdr_read_scaler_unit(const uint8_t *p, uint32_t avail, int8_t *scaler, uint8_t *unit)
{
    if ((avail < 6U) || (p[0] != AXDR_TAG_STRUCTURE) || (p[1] != 2U) ||
        (p[2] != AXDR_TAG_INTEGER8) || (p[4] != AXDR_TAG_ENUM)) {
        return -1;
    }
    *scaler = (int8_t)p[3];
    *unit = p[5];
    return 6;
}

int csm_axdr_read_container(const uint8_t *p, uint32_t avail, uint8_t tag, uint32_t *count)
{
    if ((avail < 2U) || (p[0] != tag)) {
        return -1;
    }
    int lb = csm_axdr_ber_len(&p[1], avail - 1U, count);
    return (lb < 0) ? -1 : (1 + lb);
}

int csm_axdr_write_datetime(uint8_t *out, uint32_t max, const csm_datetime_t *dt)
{
    if (max < 14U) {
        return -1;
    }
    out[0]  = AXDR_TAG_OCTETSTRING;
    out[1]  = 12U;
    out[2]  = (uint8_t)(dt->year >> 8);
    out[3]  = (uint8_t)dt->year;
    out[4]  = dt->month;
    out[5]  = dt->day;
    out[6]  = dt->wday;
    out[7]  = dt->hour;
    out[8]  = dt->min;
    out[9]  = dt->sec;
    out[10] = dt->hundredths;
    out[11] = (uint8_t)((uint16_t)dt->deviation >> 8);
    out[12] = (uint8_t)dt->deviation;
    out[13] = dt->status;
    return 14;
}

int csm_client_encode_selective_access_by_entry(csm_array *array, uint32_t from_entry, uint32_t to_entry,
                                                uint16_t from_value, uint16_t to_value)
{
    int valid = csm_array_write_u8(array, 2U);
    valid = valid && csm_array_write_u8(array, AXDR_TAG_STRUCTURE);
    valid = valid && csm_array_write_u8(array, 4U);
    valid = valid && csm_array_write_u8(array, AXDR_TAG_UNSIGNED32);
    valid = valid && csm_array_write_u32(array, from_entry);
    valid = valid && csm_array_write_u8(array, AXDR_TAG_UNSIGNED32);
    valid = valid && csm_array_write_u32(array, to_entry);
    valid = valid && csm_array_write_u8(array, AXDR_TAG_UNSIGNED16);
    valid = valid && csm_array_write_u16(array, from_value);
    valid = valid && csm_array_write_u8(array, AXDR_TAG_UNSIGNED16);
    valid = valid && csm_array_write_u16(array, to_value);
    return valid;
}

static int encode_request(uint8_t *out, uint32_t max, enum csm_service svc, enum svc_request type,
                          uint8_t invoke_id, uint16_t class_id, const uint8_t obis[6], int8_t id,
                          const uint8_t *sel, uint32_t sel_len, const uint8_t *data, uint32_t data_len,
                          uint32_t block_number)
{
    csm_request req;
    memset(&req, 0, sizeof(req));
    req.type = type;
    req.sender_invoke_id = invoke_id;
    req.db_request.service = svc;
    req.db_request.block_number = block_number;
    if (type == SVC_REQUEST_NORMAL) {
        req.db_request.logical_name.class_id = class_id;
        memcpy(&req.db_request.logical_name.obis.A, obis, 6U);
        req.db_request.logical_name.id = id;
        if ((sel != NULL) && (sel_len > 0U)) {
            req.db_request.sel_access.enable = 1U;
            csm_array_init(&req.db_request.sel_access.data, (uint8_t *)sel, sel_len, sel_len, 0U);
        }
        if ((data != NULL) && (data_len > 0U)) {
            req.db_request.additional_data.enable = 1U;
            csm_array_init(&req.db_request.additional_data.data, (uint8_t *)data, data_len, data_len, 0U);
        }
    }
    csm_array arr;
    csm_array_init(&arr, out, max, 0U, 0U);
    if (!svc_request_encoder(&req, &arr)) {
        return -1;
    }
    return (int)csm_array_written(&arr);
}

int csm_client_encode_get(uint8_t *out, uint32_t max, uint8_t invoke_id, uint16_t class_id,
                          const uint8_t obis[6], int8_t attr, const uint8_t *sel, uint32_t sel_len)
{
    return encode_request(out, max, SVC_GET, SVC_REQUEST_NORMAL, invoke_id, class_id, obis, attr,
                          sel, sel_len, NULL, 0U, 0U);
}

int csm_client_encode_get_next(uint8_t *out, uint32_t max, uint8_t invoke_id, uint32_t block_number)
{
    static const uint8_t none[6] = { 0 };
    return encode_request(out, max, SVC_GET, SVC_REQUEST_NEXT, invoke_id, 0U, none, 0,
                          NULL, 0U, NULL, 0U, block_number);
}

int csm_client_encode_set(uint8_t *out, uint32_t max, uint8_t invoke_id, uint16_t class_id,
                          const uint8_t obis[6], int8_t attr, const uint8_t *data, uint32_t data_len)
{
    return encode_request(out, max, SVC_SET, SVC_REQUEST_NORMAL, invoke_id, class_id, obis, attr,
                          NULL, 0U, data, data_len, 0U);
}

int csm_client_encode_action(uint8_t *out, uint32_t max, uint8_t invoke_id, uint16_t class_id,
                             const uint8_t obis[6], int8_t method, const uint8_t *data, uint32_t data_len)
{
    return encode_request(out, max, SVC_ACTION, SVC_REQUEST_NORMAL, invoke_id, class_id, obis, method,
                          NULL, 0U, data, data_len, 0U);
}

int csm_client_datablock_raw(csm_array *array, const uint8_t **data, uint32_t *len)
{
    uint8_t choice = 0U;
    if (!csm_array_read_u8(array, &choice) || (choice != 0U)) {
        return -1;
    }
    uint32_t avail = csm_array_unread(array);
    const uint8_t *p = csm_array_rd_data(array);
    uint32_t n = 0U;
    int lb = csm_axdr_ber_len(p, avail, &n);
    if ((lb < 0) || ((uint32_t)lb + n > avail)) {
        return -1;
    }
    *data = &p[lb];
    *len = n;
    return 0;
}

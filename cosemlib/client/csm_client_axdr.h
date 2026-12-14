/**
 * A-XDR read helpers and client-side request helpers (GET-Next, selective access by entry,
 * data-block raw data).
 *
 * This software may be modified and distributed under the terms of the MIT license.
 */
#ifndef CSM_CLIENT_AXDR_H
#define CSM_CLIENT_AXDR_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "csm_array.h"
#include "csm_definitions.h"

#define AXDR_TAG_FLOAT32    23U
#define AXDR_TAG_FLOAT64    24U
#define AXDR_TAG_DATETIME   25U

typedef struct
{
    uint16_t year;
    uint8_t  month;
    uint8_t  day;
    uint8_t  wday;
    uint8_t  hour;
    uint8_t  min;
    uint8_t  sec;
    uint8_t  hundredths;
    int16_t  deviation;
    uint8_t  status;
} csm_datetime_t;

int csm_axdr_ber_len(const uint8_t *p, uint32_t avail, uint32_t *len);
int csm_axdr_skip(const uint8_t *p, uint32_t avail);
int csm_axdr_read_uint(const uint8_t *p, uint32_t avail, uint64_t *val);
int csm_axdr_read_int(const uint8_t *p, uint32_t avail, int64_t *val);
int csm_axdr_read_number(const uint8_t *p, uint32_t avail, double *val);
int csm_axdr_read_string(const uint8_t *p, uint32_t avail, const uint8_t **data, uint32_t *len);
int csm_axdr_read_bytes(const uint8_t *p, uint32_t avail, const uint8_t **data, uint32_t *nbytes);
int csm_axdr_read_datetime(const uint8_t *p, uint32_t avail, csm_datetime_t *dt);
int csm_axdr_read_scaler_unit(const uint8_t *p, uint32_t avail, int8_t *scaler, uint8_t *unit);
int csm_axdr_read_container(const uint8_t *p, uint32_t avail, uint8_t tag, uint32_t *count);

int csm_axdr_write_datetime(uint8_t *out, uint32_t max, const csm_datetime_t *dt);

int csm_client_encode_selective_access_by_entry(csm_array *array, uint32_t from_entry, uint32_t to_entry,
                                                uint16_t from_value, uint16_t to_value);

int csm_client_encode_get(uint8_t *out, uint32_t max, uint8_t invoke_id, uint16_t class_id,
                          const uint8_t obis[6], int8_t attr, const uint8_t *sel, uint32_t sel_len);
int csm_client_encode_get_next(uint8_t *out, uint32_t max, uint8_t invoke_id, uint32_t block_number);
int csm_client_encode_set(uint8_t *out, uint32_t max, uint8_t invoke_id, uint16_t class_id,
                          const uint8_t obis[6], int8_t attr, const uint8_t *data, uint32_t data_len);
int csm_client_encode_action(uint8_t *out, uint32_t max, uint8_t invoke_id, uint16_t class_id,
                             const uint8_t obis[6], int8_t method, const uint8_t *data, uint32_t data_len);

int csm_client_datablock_raw(csm_array *array, const uint8_t **data, uint32_t *len);

#ifdef __cplusplus
}
#endif

#endif

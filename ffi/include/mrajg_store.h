/**
 * @file mrajg_store.h
 * @brief C interface to the MRDB reader (implemented in Rust, crate mrajg-ffi).
 *
 * All functions return >= 0 on success and a negative MRAJG_DB_E_* code on failure.
 * Strings are copied into caller buffers and always NUL-terminated.
 * Keep in sync with ffi/src/lib.rs (tests/c/test_store_abi.c checks sizes and behaviour).
 */
#ifndef MRAJG_STORE_H
#define MRAJG_STORE_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MRAJG_DB_E_IO (-1)
#define MRAJG_DB_E_BAD_MAGIC (-2)
#define MRAJG_DB_E_BAD_VERSION (-3)
#define MRAJG_DB_E_TRUNCATED (-4)
#define MRAJG_DB_E_CORRUPT (-5)
#define MRAJG_DB_E_RANGE (-6)
#define MRAJG_DB_E_CRC (-7)
#define MRAJG_DB_E_NULL (-8)

/** group kinds */
#define MRAJG_DB_COMPOSERS 0u
#define MRAJG_DB_ERAS 1u
/** list kinds (arg = composer/era index for the last two) */
#define MRAJG_DB_LIST_ALL 0u
#define MRAJG_DB_LIST_COMPOSER 1u
#define MRAJG_DB_LIST_ERA 2u
/** piece text fields */
#define MRAJG_DB_F_TITLE 0u
#define MRAJG_DB_F_PATH 1u
#define MRAJG_DB_F_COMPOSER 2u
#define MRAJG_DB_F_ERA 3u
#define MRAJG_DB_F_PERFORMER 4u
#define MRAJG_DB_F_INSTRUMENTATION 5u

/** read_at(ctx, offset, buf, len): fill buf with len bytes at offset; return 0 on success. */
typedef struct {
    void *ctx;
    int32_t (*read_at)(void *ctx, uint32_t off, uint8_t *buf, uint32_t len);
} MrajgSource;

/** Open database handle: plain data, copyable. */
typedef struct {
    MrajgSource src;
    uint32_t hdr[13];
} MrajgDb;

uint32_t mrajg_abi_db_size(void); /* sizeof(MrajgDb) according to Rust */
int32_t mrajg_db_open(const MrajgSource *src, MrajgDb *out);
int32_t mrajg_db_verify(const MrajgDb *db);
uint32_t mrajg_db_piece_count(const MrajgDb *db);
uint32_t mrajg_db_group_count(const MrajgDb *db, uint32_t kind);
int32_t mrajg_db_group_name(const MrajgDb *db, uint32_t kind, uint32_t gid, char *buf, uint32_t cap);
int64_t mrajg_db_list_len(const MrajgDb *db, uint32_t kind, uint32_t arg);
int32_t mrajg_db_list_id(const MrajgDb *db, uint32_t kind, uint32_t arg, uint32_t rank, uint32_t *out_id);
int32_t mrajg_db_piece_field(const MrajgDb *db, uint32_t id, uint32_t field, char *buf, uint32_t cap);
int32_t mrajg_db_piece_length(const MrajgDb *db, uint32_t id, uint32_t *out);

#ifdef __cplusplus
}
#endif
#endif

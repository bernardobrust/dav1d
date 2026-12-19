/*
 * Modified Library Code
 */

#ifndef DAV1D_COMPRESSION_DATA_H
#define DAV1D_COMPRESSION_DATA_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DAV1D_COMPRESSION_DATA_VERSION 1

enum Dav1dCompressionBlockFlags {
    DAV1D_COMPRESSION_BLOCK_INTRA = 1 << 0,
    DAV1D_COMPRESSION_BLOCK_SKIP = 1 << 1,
    DAV1D_COMPRESSION_BLOCK_INTRABC = 1 << 2,
    DAV1D_COMPRESSION_BLOCK_COMPOUND = 1 << 3,
};

enum Dav1dCompressionPartitionType {
    DAV1D_COMPRESSION_PARTITION_NONE,
    DAV1D_COMPRESSION_PARTITION_H,
    DAV1D_COMPRESSION_PARTITION_V,
    DAV1D_COMPRESSION_PARTITION_SPLIT,
    DAV1D_COMPRESSION_PARTITION_T_TOP_SPLIT,
    DAV1D_COMPRESSION_PARTITION_T_BOTTOM_SPLIT,
    DAV1D_COMPRESSION_PARTITION_T_LEFT_SPLIT,
    DAV1D_COMPRESSION_PARTITION_T_RIGHT_SPLIT,
    DAV1D_COMPRESSION_PARTITION_H4,
    DAV1D_COMPRESSION_PARTITION_V4,
};

enum Dav1dCompressionTransformType {
    DAV1D_COMPRESSION_TX_DCT_DCT,
    DAV1D_COMPRESSION_TX_ADST_DCT,
    DAV1D_COMPRESSION_TX_DCT_ADST,
    DAV1D_COMPRESSION_TX_ADST_ADST,
    DAV1D_COMPRESSION_TX_FLIPADST_DCT,
    DAV1D_COMPRESSION_TX_DCT_FLIPADST,
    DAV1D_COMPRESSION_TX_FLIPADST_FLIPADST,
    DAV1D_COMPRESSION_TX_ADST_FLIPADST,
    DAV1D_COMPRESSION_TX_FLIPADST_ADST,
    DAV1D_COMPRESSION_TX_IDTX,
    DAV1D_COMPRESSION_TX_V_DCT,
    DAV1D_COMPRESSION_TX_H_DCT,
    DAV1D_COMPRESSION_TX_V_ADST,
    DAV1D_COMPRESSION_TX_H_ADST,
    DAV1D_COMPRESSION_TX_V_FLIPADST,
    DAV1D_COMPRESSION_TX_H_FLIPADST,
    DAV1D_COMPRESSION_TX_WHT_WHT,
};

enum Dav1dCompressionBlockLevel {
    DAV1D_COMPRESSION_LEVEL_128X128,
    DAV1D_COMPRESSION_LEVEL_64X64,
    DAV1D_COMPRESSION_LEVEL_32X32,
    DAV1D_COMPRESSION_LEVEL_16X16,
    DAV1D_COMPRESSION_LEVEL_8X8,
};

enum Dav1dCompressionIntraMode {
    DAV1D_COMPRESSION_INTRA_DC,
    DAV1D_COMPRESSION_INTRA_VERTICAL,
    DAV1D_COMPRESSION_INTRA_HORIZONTAL,
    DAV1D_COMPRESSION_INTRA_DIAGONAL_DOWN_LEFT,
    DAV1D_COMPRESSION_INTRA_DIAGONAL_DOWN_RIGHT,
    DAV1D_COMPRESSION_INTRA_VERTICAL_RIGHT,
    DAV1D_COMPRESSION_INTRA_HORIZONTAL_DOWN,
    DAV1D_COMPRESSION_INTRA_HORIZONTAL_UP,
    DAV1D_COMPRESSION_INTRA_VERTICAL_LEFT,
    DAV1D_COMPRESSION_INTRA_SMOOTH,
    DAV1D_COMPRESSION_INTRA_SMOOTH_VERTICAL,
    DAV1D_COMPRESSION_INTRA_SMOOTH_HORIZONTAL,
    DAV1D_COMPRESSION_INTRA_PAETH,
    DAV1D_COMPRESSION_INTRA_CFL_OR_FILTER,
};

enum Dav1dCompressionInterMode {
    DAV1D_COMPRESSION_INTER_NEAREST,
    DAV1D_COMPRESSION_INTER_NEAR,
    DAV1D_COMPRESSION_INTER_GLOBAL,
    DAV1D_COMPRESSION_INTER_NEW,
    DAV1D_COMPRESSION_INTER_NEAREST_NEAREST,
    DAV1D_COMPRESSION_INTER_NEAR_NEAR,
    DAV1D_COMPRESSION_INTER_NEAREST_NEW,
    DAV1D_COMPRESSION_INTER_NEW_NEAREST,
    DAV1D_COMPRESSION_INTER_NEAR_NEW,
    DAV1D_COMPRESSION_INTER_NEW_NEAR,
    DAV1D_COMPRESSION_INTER_GLOBAL_GLOBAL,
    DAV1D_COMPRESSION_INTER_NEW_NEW,
};

typedef struct Dav1dCompressionBlock {
    uint16_t x, y, w, h;
    uint8_t partition, partition_level, flags, prediction_mode[2];
    int8_t reference[2], y_angle, uv_angle, cfl_alpha[2];
    int16_t temporal_offset[2];
    int16_t motion_x[2], motion_y[2];
    uint8_t reference_slot[2], reference_order_hint[2], n_references;
    uint8_t palette_size[2], filter_intra_mode, motion_mode;
    uint16_t palette[3][8];
} Dav1dCompressionBlock;

typedef struct Dav1dCompressionPartition {
    uint16_t x, y, w, h;
    uint8_t partition, level, forced;
} Dav1dCompressionPartition;

typedef struct Dav1dCompressionTransform {
    uint16_t x, y, w, h;
    uint8_t plane, type, skipped;
} Dav1dCompressionTransform;

typedef struct Dav1dCompressionGlobalMotion {
    uint8_t reference, reference_slot, order_hint, type;
    int32_t matrix[6];
} Dav1dCompressionGlobalMotion;

/* All offsets are byte offsets from this header. Zero counts use zero offsets. */
typedef struct Dav1dCompressionData {
    uint32_t version, total_size;
    uint32_t n_blocks, n_partitions, n_transforms, n_global_motion;
    uint32_t blocks_offset, partitions_offset, transforms_offset;
    uint32_t global_motion_offset;
} Dav1dCompressionData;

static inline const Dav1dCompressionBlock *
dav1d_compression_blocks(const Dav1dCompressionData *data)
{
    return data && data->blocks_offset ?
           (const Dav1dCompressionBlock *)((const uint8_t *)data + data->blocks_offset) : 0;
}

static inline const Dav1dCompressionPartition *
dav1d_compression_partitions(const Dav1dCompressionData *data)
{
    return data && data->partitions_offset ?
           (const Dav1dCompressionPartition *)((const uint8_t *)data + data->partitions_offset) : 0;
}

static inline const Dav1dCompressionTransform *
dav1d_compression_transforms(const Dav1dCompressionData *data)
{
    return data && data->transforms_offset ?
           (const Dav1dCompressionTransform *)((const uint8_t *)data + data->transforms_offset) : 0;
}

static inline const Dav1dCompressionGlobalMotion *
dav1d_compression_global_motion(const Dav1dCompressionData *data)
{
    return data && data->global_motion_offset ?
           (const Dav1dCompressionGlobalMotion *)((const uint8_t *)data + data->global_motion_offset) : 0;
}

#ifdef __cplusplus
}
#endif

#endif

/*
 * Modified Library Code
 */

#include "config.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "src/compression_data.h"
#include "src/ref.h"

static int reserve_records(void **ptr, size_t *capacity, size_t needed,
                           size_t record_size)
{
    size_t next = *capacity ? *capacity : 256;
    void *tmp;

    while (next < needed) {
        if (next > SIZE_MAX / 2) return 0;
        next *= 2;
    }
    if (next > SIZE_MAX / record_size) return 0;
    tmp = dav1d_realloc(ALLOC_BLOCK, *ptr, next * record_size);
    if (!tmp) return 0;
    *ptr = tmp;
    *capacity = next;
    return 1;
}

static int compare_block(const void *a, const void *b)
{
    const Dav1dCompressionBlock *x = a, *y = b;
    return x->y != y->y ? (x->y < y->y ? -1 : 1) :
           x->x != y->x ? (x->x < y->x ? -1 : 1) : 0;
}

static int compare_partition(const void *a, const void *b)
{
    const Dav1dCompressionPartition *x = a, *y = b;
    return x->y != y->y ? (x->y < y->y ? -1 : 1) :
           x->x != y->x ? (x->x < y->x ? -1 : 1) :
           x->level != y->level ? (x->level < y->level ? -1 : 1) : 0;
}

static int compare_transform(const void *a, const void *b)
{
    const Dav1dCompressionTransform *x = a, *y = b;
    return x->plane != y->plane ? (x->plane < y->plane ? -1 : 1) :
           x->y != y->y ? (x->y < y->y ? -1 : 1) :
           x->x != y->x ? (x->x < y->x ? -1 : 1) : 0;
}

int dav1d_compression_data_alloc(Dav1dFrameContext *const f)
{
    if (!f->c->export_compression_data) return 0;
    f->n_compression_blocks = 0;
    f->n_compression_partitions = 0;
    f->n_compression_transforms = 0;
    f->compression_data_error = 0;
    return 0;
}

void dav1d_compression_capture_block(const Dav1dTaskContext *const t,
                                     const Av1Block *const b,
                                     const int bw4, const int bh4,
                                     const int partition, const int level)
{
    Dav1dFrameContext *const f = (Dav1dFrameContext *)t->f;
    Dav1dCompressionBlock record = { 0 };

    if (!f->c->export_compression_data || t->frame_thread.pass == 2) return;
    record.x = t->bx * 4;
    record.y = t->by * 4;
    record.w = bw4 * 4;
    record.h = bh4 * 4;
    record.partition = partition;
    record.partition_level = level;
    record.flags = (b->intra ? DAV1D_COMPRESSION_BLOCK_INTRA : 0) |
                   (b->skip ? DAV1D_COMPRESSION_BLOCK_SKIP : 0) |
                   (!b->intra && b->comp_type != COMP_INTER_NONE ?
                    DAV1D_COMPRESSION_BLOCK_COMPOUND : 0);
    record.prediction_mode[0] = b->intra ? b->y_mode : b->inter_mode;
    record.prediction_mode[1] = b->intra ? b->uv_mode : 0;
    record.y_angle = b->intra ? b->y_angle : 0;
    record.uv_angle = b->intra ? b->uv_angle : 0;
    record.cfl_alpha[0] = b->intra ? b->cfl_alpha[0] : 0;
    record.cfl_alpha[1] = b->intra ? b->cfl_alpha[1] : 0;
    record.palette_size[0] = b->intra ? b->pal_sz[0] : 0;
    record.palette_size[1] = b->intra ? b->pal_sz[1] : 0;
    record.filter_intra_mode = b->intra && b->y_mode == FILTER_PRED ? b->y_angle : 0;
    record.motion_mode = b->intra ? 0 : b->motion_mode;
    if (b->intra && (record.palette_size[0] || record.palette_size[1])) {
        size_t pal_idx = ((size_t)(t->by >> 1) + (t->bx & 1)) *
                         (f->b4_stride >> 1) + (t->bx >> 1) + (t->by & 1);
        for (int plane = 0; plane < 3; plane++) {
            const int n = plane == 0 ? record.palette_size[0] : record.palette_size[1];
            if (!n) continue;
            if (t->frame_thread.pass) {
                const pixel *values = f->frame_thread.pal[pal_idx][plane];
                for (int i = 0; i < n; i++) record.palette[plane][i] = values[i];
            } else if (f->cur.p.bpc <= 8) {
                for (int i = 0; i < n; i++)
                    record.palette[plane][i] = t->scratch.pal_8bpc[plane][i];
            } else {
                for (int i = 0; i < n; i++)
                    record.palette[plane][i] = t->scratch.pal_16bpc[plane][i];
            }
        }
    }
    record.reference[0] = record.reference[1] = -1;
    if (!b->intra) {
        record.n_references = b->comp_type == COMP_INTER_NONE ? 1 : 2;
        for (int i = 0; i < record.n_references; i++) {
            const int ref = b->ref[i];
            record.reference[i] = ref;
            record.motion_x[i] = b->mv[i].x;
            record.motion_y[i] = b->mv[i].y;
            record.temporal_offset[i] = INT16_MIN;
            if (ref >= 0 && ref < 7 && f->refp[ref].p.frame_hdr) {
                const int slot = f->frame_hdr->refidx[ref];
                const int hint = f->refp[ref].p.frame_hdr->frame_offset;
                const int bits = f->seq_hdr->order_hint_n_bits;
                record.reference_slot[i] = slot;
                record.reference_order_hint[i] = hint;
                if (bits > 0) {
                    const int mask = (1 << bits) - 1;
                    int diff = (hint - f->frame_hdr->frame_offset) & mask;
                    if (diff >= (1 << (bits - 1))) diff -= 1 << bits;
                    record.temporal_offset[i] = diff;
                }
            }
        }
        if (f->frame_hdr->allow_intrabc && b->ref[0] < 0)
            record.flags |= DAV1D_COMPRESSION_BLOCK_INTRABC;
    }

    pthread_mutex_lock(&f->compression_data_lock);
    if (!reserve_records((void **)&f->compression_blocks,
                         &f->cap_compression_blocks,
                         f->n_compression_blocks + 1, sizeof(record)))
        f->compression_data_error = 1;
    else
        f->compression_blocks[f->n_compression_blocks++] = record;
    pthread_mutex_unlock(&f->compression_data_lock);
}

void dav1d_compression_capture_partition(const Dav1dTaskContext *const t,
                                         const int level, const int partition,
                                         const int forced)
{
    Dav1dFrameContext *const f = (Dav1dFrameContext *)t->f;
    Dav1dCompressionPartition record;
    const int side = (16 >> level) * 4;

    if (!f->c->export_compression_data || t->frame_thread.pass == 2) return;
    record.x = t->bx * 4;
    record.y = t->by * 4;
    record.w = record.h = side;
    record.partition = partition;
    record.level = level;
    record.forced = forced;
    pthread_mutex_lock(&f->compression_data_lock);
    if (!reserve_records((void **)&f->compression_partitions,
                         &f->cap_compression_partitions,
                         f->n_compression_partitions + 1, sizeof(record)))
        f->compression_data_error = 1;
    else
        f->compression_partitions[f->n_compression_partitions++] = record;
    pthread_mutex_unlock(&f->compression_data_lock);
}

void dav1d_compression_capture_transform(const Dav1dTaskContext *const t,
                                         const Av1Block *const b,
                                         const int plane, const int tx,
                                         const int tx_type, const int skipped)
{
    Dav1dFrameContext *const f = (Dav1dFrameContext *)t->f;
    const int ss_hor = plane && f->cur.p.layout != DAV1D_PIXEL_LAYOUT_I444;
    const int ss_ver = plane && f->cur.p.layout == DAV1D_PIXEL_LAYOUT_I420;
    const TxfmInfo *const dim = &dav1d_txfm_dimensions[tx];
    Dav1dCompressionTransform record;

    if (!f->c->export_compression_data || t->frame_thread.pass == 2) return;
    record.x = (t->bx * 4) >> ss_hor;
    record.y = (t->by * 4) >> ss_ver;
    record.w = dim->w * 4;
    record.h = dim->h * 4;
    record.plane = plane;
    record.type = tx_type;
    record.skipped = skipped;
    (void)b;
    pthread_mutex_lock(&f->compression_data_lock);
    if (!reserve_records((void **)&f->compression_transforms,
                         &f->cap_compression_transforms,
                         f->n_compression_transforms + 1, sizeof(record)))
        f->compression_data_error = 1;
    else
        f->compression_transforms[f->n_compression_transforms++] = record;
    pthread_mutex_unlock(&f->compression_data_lock);
}

void dav1d_picture_set_compression_data(Dav1dPicture *const p,
                                        Dav1dCompressionData *const data,
                                        Dav1dRef *const ref)
{
    dav1d_ref_dec(&p->compression_data_ref);
    p->compression_data = data;
    p->compression_data_ref = ref;
    if (ref) dav1d_ref_inc(ref);
}

int dav1d_compression_data_finalize(Dav1dFrameContext *const f)
{
    size_t total = sizeof(Dav1dCompressionData), blocks_off, parts_off;
    size_t tx_off, gm_off, gm_count = 0;
    Dav1dRef *ref;
    Dav1dCompressionData *data;
    Dav1dContext *const c = (Dav1dContext *)f->c;

    if (!c->export_compression_data) return 0;
    if (f->compression_data_error) return DAV1D_ERR(ENOMEM);
    if (!f->frame_hdr->show_frame && !c->output_invisible_frames) return 0;
    if (f->frame_hdr->frame_type == DAV1D_FRAME_TYPE_INTER ||
        f->frame_hdr->frame_type == DAV1D_FRAME_TYPE_SWITCH)
        gm_count = DAV1D_REFS_PER_FRAME;

    blocks_off = total;
    if (f->n_compression_blocks > (SIZE_MAX - total) / sizeof(*f->compression_blocks))
        return DAV1D_ERR(ENOMEM);
    total += f->n_compression_blocks * sizeof(*f->compression_blocks);
    parts_off = total;
    if (f->n_compression_partitions > (SIZE_MAX - total) / sizeof(*f->compression_partitions))
        return DAV1D_ERR(ENOMEM);
    total += f->n_compression_partitions * sizeof(*f->compression_partitions);
    tx_off = total;
    if (f->n_compression_transforms > (SIZE_MAX - total) / sizeof(*f->compression_transforms))
        return DAV1D_ERR(ENOMEM);
    total += f->n_compression_transforms * sizeof(*f->compression_transforms);
    gm_off = total;
    if (gm_count > (SIZE_MAX - total) / sizeof(Dav1dCompressionGlobalMotion))
        return DAV1D_ERR(ENOMEM);
    total += gm_count * sizeof(Dav1dCompressionGlobalMotion);
    if (total > UINT32_MAX) return DAV1D_ERR(ENOMEM);

    qsort(f->compression_blocks, f->n_compression_blocks,
          sizeof(*f->compression_blocks), compare_block);
    qsort(f->compression_partitions, f->n_compression_partitions,
          sizeof(*f->compression_partitions), compare_partition);
    qsort(f->compression_transforms, f->n_compression_transforms,
          sizeof(*f->compression_transforms), compare_transform);

    ref = dav1d_ref_create(ALLOC_BLOCK, total);
    if (!ref) return DAV1D_ERR(ENOMEM);
    data = ref->data;
    memset(data, 0, total);
    data->version = DAV1D_COMPRESSION_DATA_VERSION;
    data->total_size = total;
    data->n_blocks = f->n_compression_blocks;
    data->n_partitions = f->n_compression_partitions;
    data->n_transforms = f->n_compression_transforms;
    data->n_global_motion = gm_count;
    data->blocks_offset = f->n_compression_blocks ? blocks_off : 0;
    data->partitions_offset = f->n_compression_partitions ? parts_off : 0;
    data->transforms_offset = f->n_compression_transforms ? tx_off : 0;
    data->global_motion_offset = gm_count ? gm_off : 0;
    if (f->n_compression_blocks)
        memcpy((uint8_t *)data + blocks_off, f->compression_blocks,
               f->n_compression_blocks * sizeof(*f->compression_blocks));
    if (f->n_compression_partitions)
        memcpy((uint8_t *)data + parts_off, f->compression_partitions,
               f->n_compression_partitions * sizeof(*f->compression_partitions));
    if (f->n_compression_transforms)
        memcpy((uint8_t *)data + tx_off, f->compression_transforms,
               f->n_compression_transforms * sizeof(*f->compression_transforms));
    if (gm_count) {
        Dav1dCompressionGlobalMotion *gm = (void *)((uint8_t *)data + gm_off);
        for (size_t i = 0; i < gm_count; i++) {
            gm[i].reference = i;
            gm[i].reference_slot = f->frame_hdr->refidx[i];
            gm[i].order_hint = f->refp[i].p.frame_hdr ?
                               f->refp[i].p.frame_hdr->frame_offset : 0;
            gm[i].type = f->frame_hdr->gmv[i].type;
            memcpy(gm[i].matrix, f->frame_hdr->gmv[i].matrix,
                   sizeof(gm[i].matrix));
        }
    }

    dav1d_picture_set_compression_data(&f->sr_cur.p, data, ref);
    dav1d_picture_set_compression_data(&f->cur, data, ref);
    if (c->n_fc == 1)
        dav1d_picture_set_compression_data(&c->out.p, data, ref);
    else {
        const unsigned idx = (unsigned)(f - c->fc);
        dav1d_picture_set_compression_data(&c->frame_thread.out_delayed[idx].p,
                                           data, ref);
    }
    for (int i = 0; i < 8; i++)
        if (c->refs[i].p.p.frame_hdr == f->frame_hdr)
            dav1d_picture_set_compression_data(&c->refs[i].p.p, data, ref);
    dav1d_ref_dec(&ref);
    return 0;
}

void dav1d_compression_data_unref(Dav1dFrameContext *const f)
{
    f->n_compression_blocks = 0;
    f->n_compression_partitions = 0;
    f->n_compression_transforms = 0;
    f->compression_data_error = 0;
}

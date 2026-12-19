#ifndef DAV1D_SRC_COMPRESSION_DATA_H
#define DAV1D_SRC_COMPRESSION_DATA_H

#include "src/internal.h"

int dav1d_compression_data_alloc(Dav1dFrameContext *f);
void dav1d_compression_capture_block(const Dav1dTaskContext *t,
                                    const Av1Block *b, int bw4, int bh4,
                                    int partition, int level);
void dav1d_compression_capture_partition(const Dav1dTaskContext *t,
                                         int level, int partition,
                                         int forced);
void dav1d_compression_capture_transform(const Dav1dTaskContext *t,
                                         const Av1Block *b, int plane,
                                         int tx, int tx_type, int skipped);
int dav1d_compression_data_finalize(Dav1dFrameContext *f);
void dav1d_compression_data_unref(Dav1dFrameContext *f);
void dav1d_picture_set_compression_data(Dav1dPicture *p,
                                        Dav1dCompressionData *data,
                                        Dav1dRef *ref);

#endif

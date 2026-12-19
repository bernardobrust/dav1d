/*
 * Modified Library Code
 */

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "dav1d/dav1d.h"
#include "dav1d/compression_data.h"
#include "input/input.h"

static int validate_data(const Dav1dCompressionData *data)
{
    return data && data->version == DAV1D_COMPRESSION_DATA_VERSION &&
           data->total_size >= sizeof(*data) &&
           data->blocks_offset <= data->total_size &&
           data->partitions_offset <= data->total_size &&
           data->transforms_offset <= data->total_size &&
           data->global_motion_offset <= data->total_size;
}

static void print_summary(const Dav1dPicture *pic, const unsigned frame)
{
    const Dav1dCompressionData *data = pic->compression_data;
    printf("frame=%u", frame);
    if (!validate_data(data)) {
        puts(" compression_data=missing_or_invalid");
        return;
    }
    printf(" blocks=%" PRIu32 " partitions=%" PRIu32
           " transforms=%" PRIu32 " global_motion=%" PRIu32 "\n",
           data->n_blocks, data->n_partitions, data->n_transforms,
           data->n_global_motion);
}

int main(const int argc, char *const argv[])
{
    DemuxerContext *input = NULL;
    Dav1dContext *decoder = NULL;
    Dav1dData data = { 0 };
    Dav1dPicture pic = { 0 };
    Dav1dSettings settings;
    unsigned ignored[2], num_frames, frame = 0;
    int res;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <AV1 IVF, Annex-B, or Section 5 input>\n",
                argv[0]);
        return 1;
    }
    if ((res = input_open(&input, NULL, argv[1], ignored, &num_frames,
                          ignored)) < 0) {
        fprintf(stderr, "Unable to open input: %s\n", strerror(-res));
        return 1;
    }

    dav1d_default_settings(&settings);
    settings.export_compression_data = 1;
    if ((res = dav1d_open(&decoder, &settings)) < 0) {
        fprintf(stderr, "Unable to open decoder: %s\n", strerror(-res));
        input_close(input);
        return 1;
    }

    while ((res = input_read(input, &data)) >= 0) {
        while (data.sz) {
            res = dav1d_send_data(decoder, &data);
            if (res < 0 && res != DAV1D_ERR(EAGAIN)) goto error;
            while ((res = dav1d_get_picture(decoder, &pic)) == 0) {
                print_summary(&pic, frame++);
                dav1d_picture_unref(&pic);
            }
            if (res != DAV1D_ERR(EAGAIN)) goto error;
        }
    }
    while ((res = dav1d_get_picture(decoder, &pic)) == 0) {
        print_summary(&pic, frame++);
        dav1d_picture_unref(&pic);
    }
    if (res != DAV1D_ERR(EAGAIN)) goto error;

    dav1d_close(&decoder);
    input_close(input);
    return 0;

error:
    fprintf(stderr, "Decode failed: %s\n", strerror(-res));
    dav1d_data_unref(&data);
    dav1d_picture_unref(&pic);
    dav1d_close(&decoder);
    input_close(input);
    return 1;
}

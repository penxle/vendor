// Streams an animated WebP into per-frame PNGs via WebPAnimDecoder, holding
// only the canvas and current frame in memory. Emits "<index> <timestamp_ms>"
// per frame on stdout, where timestamp is the frame's end time.
//
// Compiled inside the libwebp source tree (examples/) against its static
// libraries; see .github/workflows/build-webp-anim-frames.yml. The frame save
// path is derived from libwebp examples/anim_dump.c:
//
//   Copyright 2017 Google Inc. All Rights Reserved.
//   Use of this source code is governed by a BSD-style license that can be
//   found in the COPYING file in the root of the libwebp source tree.

#include <stdio.h>
#include <stdlib.h>

#include "../imageio/image_enc.h"
#include "../imageio/imageio_util.h"
#include "webp/decode.h"
#include "webp/demux.h"

int main(int argc, const char* argv[]) {
  if (argc != 3) {
    fprintf(stderr, "usage: webp-anim-frames <input.webp> <output-dir>\n");
    return EXIT_FAILURE;
  }

  const char* const in_path = argv[1];
  const char* const out_dir = argv[2];

  WebPData webp_data;
  WebPDataInit(&webp_data);
  if (!ImgIoUtilReadFile(in_path, &webp_data.bytes, &webp_data.size)) {
    fprintf(stderr, "Error reading file: %s\n", in_path);
    return EXIT_FAILURE;
  }

  int error = 0;
  uint32_t index = 0;
  WebPAnimInfo info;

  WebPAnimDecoder* const dec = WebPAnimDecoderNew(&webp_data, NULL);
  if (dec == NULL) {
    fprintf(stderr, "Error parsing image: %s\n", in_path);
    error = 1;
    goto End;
  }

  if (!WebPAnimDecoderGetInfo(dec, &info)) {
    fprintf(stderr, "Error getting global info about the animation\n");
    error = 1;
    goto End;
  }

  while (!error && WebPAnimDecoderHasMoreFrames(dec)) {
    uint8_t* frame_rgba;
    int timestamp;
    if (!WebPAnimDecoderGetNext(dec, &frame_rgba, &timestamp)) {
      fprintf(stderr, "Error decoding frame #%u\n", index);
      error = 1;
      break;
    }

    WebPDecBuffer buffer;
    if (!WebPInitDecBuffer(&buffer)) {
      fprintf(stderr, "Cannot init dec buffer\n");
      error = 1;
      break;
    }
    buffer.colorspace = MODE_RGBA;
    buffer.is_external_memory = 1;
    buffer.width = info.canvas_width;
    buffer.height = info.canvas_height;
    buffer.u.RGBA.rgba = frame_rgba;
    buffer.u.RGBA.stride = buffer.width * sizeof(uint32_t);
    buffer.u.RGBA.size = (size_t)buffer.u.RGBA.stride * buffer.height;

    char out_file[1024];
    snprintf(out_file, sizeof(out_file), "%s/frame_%05u.png", out_dir, index);
    if (!WebPSaveImage(&buffer, PNG, out_file)) {
      fprintf(stderr, "Error while saving image '%s'\n", out_file);
      error = 1;
    }
    WebPFreeDecBuffer(&buffer);

    if (!error) printf("%u %d\n", index, timestamp);
    ++index;
  }

  if (!error && index != info.frame_count) {
    fprintf(stderr, "Frame count mismatch: decoded %u, expected %u\n", index,
            info.frame_count);
    error = 1;
  }

End:
  WebPAnimDecoderDelete(dec);
  WebPDataClear(&webp_data);
  return error ? EXIT_FAILURE : EXIT_SUCCESS;
}

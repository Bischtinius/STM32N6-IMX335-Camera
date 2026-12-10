#include "camera_preprocess.h"

#include <string.h>

enum { PIXEL_STEP = 2 * CAMERA_IMAGE_SIDE };

typedef struct {
  unsigned begin, end, total;
  int32_t distance, support;
} filter_t;

static unsigned weight(int32_t distance, int32_t support)
{
  return (unsigned)(support - (distance < 0 ? -distance : distance));
}

static void prepare_filters(filter_t filters[CAMERA_IMAGE_SIDE], unsigned side,
                            unsigned offset, unsigned limit)
{
  /* Exact bilinear weights in units of 1/(2 * output side).
   * Support extends beyond the crop box, but clips at the source image edge.
   */
  int32_t support = 2 * (int32_t)(side > CAMERA_IMAGE_SIDE ? side : CAMERA_IMAGE_SIDE);
  for (unsigned i = 0; i < CAMERA_IMAGE_SIDE; ++i)
  {
    int32_t center = (int32_t)(PIXEL_STEP * offset + (2 * i + 1) * side);
    int32_t low = center - support - CAMERA_IMAGE_SIDE;
    int32_t high = center + support - CAMERA_IMAGE_SIDE;
    unsigned begin = low < 0 ? 0U : (unsigned)low / PIXEL_STEP + 1U;
    unsigned end = (unsigned)(high + PIXEL_STEP - 1) / PIXEL_STEP;
    if (end > limit) end = limit;
    int32_t distance = (int32_t)(begin * PIXEL_STEP + CAMERA_IMAGE_SIDE) - center;
    filter_t filter = {.begin = begin, .end = end, .distance = distance, .support = support};
    for (unsigned j = begin; j < end; ++j, distance += PIXEL_STEP)
      filter.total += weight(distance, support);
    filters[i] = filter;
  }
}

static void sample(const uint8_t *base, size_t step, const filter_t *filter, uint8_t *out)
{
  int32_t distance = filter->distance;
  unsigned half = filter->total / 2U;
  /* The 320×240 path needs only 32-bit arithmetic; retain wider inputs. */
  if (filter->total <= UINT32_MAX / 256U)
  {
    uint32_t sums[3] = {half, half, half};
    for (unsigned i = filter->begin; i < filter->end; ++i, distance += PIXEL_STEP)
    {
      const uint8_t *pixel = base + i * step;
      uint32_t w = weight(distance, filter->support);
      for (unsigned c = 0; c < 3; ++c) sums[c] += w * pixel[c];
    }
    for (unsigned c = 0; c < 3; ++c) out[c] = (uint8_t)(sums[c] / filter->total);
  }
  else
  {
    uint64_t sums[3] = {half, half, half};
    for (unsigned i = filter->begin; i < filter->end; ++i, distance += PIXEL_STEP)
    {
      const uint8_t *pixel = base + i * step;
      uint64_t w = weight(distance, filter->support);
      for (unsigned c = 0; c < 3; ++c) sums[c] += w * pixel[c];
    }
    for (unsigned c = 0; c < 3; ++c) out[c] = (uint8_t)(sums[c] / filter->total);
  }
}

bool camera_preprocess(const uint8_t *frame, uint16_t width, uint16_t height,
                       size_t stride, uint8_t *workspace, size_t workspace_size,
                       uint8_t output[CAMERA_IMAGE_BYTES])
{
  unsigned side = width < height ? width : height;
  if (!frame || !workspace || !output || !width || !height ||
      stride < (size_t)width * 3U ||
      workspace_size < (size_t)height * CAMERA_IMAGE_SIDE * 3U)
    return false;

  filter_t filters[CAMERA_IMAGE_SIDE];
  prepare_filters(filters, side, (width - side) / 2U, width);
  for (unsigned y = 0; y < height; ++y)
    for (unsigned x = 0; x < CAMERA_IMAGE_SIDE; ++x)
      sample(frame + y * stride, 3U, &filters[x],
             &workspace[((size_t)y * CAMERA_IMAGE_SIDE + x) * 3U]);

  prepare_filters(filters, side, (height - side) / 2U, height);
  for (unsigned y = 0; y < CAMERA_IMAGE_SIDE; ++y)
    for (unsigned x = 0; x < CAMERA_IMAGE_SIDE; ++x)
      sample(workspace + x * 3U, CAMERA_IMAGE_SIDE * 3U, &filters[y],
             &output[(y * CAMERA_IMAGE_SIDE + x) * 3U]);
  return true;
}

void camera_histogram(const uint8_t *image, size_t pixel_count, uint32_t counts[3][256])
{
  memset(counts, 0, 3U * 256U * sizeof(uint32_t));
  for (size_t i = 0; i < pixel_count; ++i)
    for (unsigned channel = 0; channel < 3U; ++channel)
      ++counts[channel][image[i * 3U + channel]];
}

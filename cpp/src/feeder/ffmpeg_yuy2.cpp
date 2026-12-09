#include "ffmpeg_yuy2.h"

#ifdef TUMON_WITH_RTSP

#include <algorithm>
#include <cmath>

#pragma warning(push)
#pragma warning(disable : 4244 4267 4100)
extern "C" {
#include <libavutil/frame.h>
#include <libswscale/swscale.h>
}
#pragma warning(pop)

namespace tumon {

bool FitFrameToYuy2(const AVFrame* frame, SwsContext** scaler, int width, int height, std::vector<uint8_t>* canvas) {
    if (frame->width <= 0 || frame->height <= 0) return false;
    // Fit into the canvas without changing the shape. YUY2 needs an even width and even left edge.
    const double scale = std::min(static_cast<double>(width) / frame->width, static_cast<double>(height) / frame->height);
    const int w = std::clamp(static_cast<int>(std::lround(frame->width * scale)) & ~1, 2, width);
    const int h = std::clamp(static_cast<int>(std::lround(frame->height * scale)), 1, height);
    const int left = ((width - w) / 2) & ~1;
    const int top = (height - h) / 2;

    *scaler = sws_getCachedContext(*scaler, frame->width, frame->height, static_cast<AVPixelFormat>(frame->format), w, h,
                                   AV_PIX_FMT_YUYV422, SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!*scaler) return false;

    // Black in YUY2 is Y=16, U=V=128.
    canvas->resize(static_cast<size_t>(width) * height * 2);
    for (size_t i = 0; i < canvas->size(); i += 2) {
        (*canvas)[i] = 16;
        (*canvas)[i + 1] = 128;
    }
    uint8_t* planes[4] = {canvas->data() + static_cast<size_t>(top) * width * 2 + static_cast<size_t>(left) * 2, nullptr, nullptr, nullptr};
    const int strides[4] = {width * 2, 0, 0, 0};
    sws_scale(*scaler, frame->data, frame->linesize, 0, frame->height, planes, strides);
    return true;
}

}  // namespace tumon

#endif

// Shared by the network camera and the phone camera: fits a decoded FFmpeg picture into a YUY2 canvas.
// Only built with FFmpeg (TUMON_WITH_RTSP).
#pragma once

#ifdef TUMON_WITH_RTSP

#include <cstdint>
#include <vector>

struct AVFrame;
struct SwsContext;

namespace tumon {

// Scales `frame` into a `width` x `height` YUY2 canvas without changing its shape; the rest is black. `scaler` is
// kept between calls (free it with sws_freeContext). Returns false if nothing could be drawn.
bool FitFrameToYuy2(const AVFrame* frame, SwsContext** scaler, int width, int height, std::vector<uint8_t>* canvas);

}  // namespace tumon

#endif

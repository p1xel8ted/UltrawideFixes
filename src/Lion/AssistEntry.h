#pragma once
#include <cmath>

namespace Lion
{
    // The first five frames of the standard assist move 76 units per tick.
    // Draw the approach from the extended edge and meet the original pose
    // before actor separation resumes. Units are horizontal world Y.
    inline double AssistShift(double y, double speed, int frame, double center,
                              double cameraWidth, int width, int height)
    {
        if (frame < 0 || frame >= 5 || height < 180 || height > 32768 ||
            width < 320 || width > 32768 || width * 9 <= height * 16 ||
            !(cameraWidth >= 100 && cameraWidth <= 5000) ||
            !(std::abs(y) <= 50000 && std::abs(center) <= 50000) ||
            !(std::abs(std::abs(speed) - 4560.0) < 0.01))
            return 0;

        const double side = speed > 0 ? -1 : 1;
        const double firstY = y + side * 76.0 * frame;
        const double radius = cameraWidth * width * 9 / (height * 32);
        // Allow room for the leading hand in the jumping pose.
        const double distance = radius + 72 - side * (firstY - center);
        if (distance <= 0 || distance > radius + 72) return 0;
        return side * distance * (5 - frame) / 5;
    }
}

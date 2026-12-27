#pragma once

#include <GLES3/gl3.h>

namespace totoyo {

// Small pictures that are calculated at the start, so the app ships no texture files.

// Repeating noise. Red: soft clouds, green: fine grain, blue: long fibers, alpha: cracks.
GLuint makeNoisePicture();
// Twigs with leaves. Red: brightness of each leaf, green: how solid it is.
GLuint makeLeafPicture();

}  // namespace totoyo

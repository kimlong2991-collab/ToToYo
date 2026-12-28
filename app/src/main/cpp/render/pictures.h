#pragma once

#include <GLES3/gl3.h>

namespace totoyo {

// Small pictures that are calculated at the start, so the app ships no texture files.

// Repeating noise. Red: soft clouds, green: fine grain, blue: long fibers, alpha: cracks.
GLuint makeNoisePicture();
// Four kinds of leaves, see LeafKind. Red: brightness, green: how solid, blue: pollen and pale
// parts, alpha: wood.
GLuint makeLeafPicture();

}  // namespace totoyo

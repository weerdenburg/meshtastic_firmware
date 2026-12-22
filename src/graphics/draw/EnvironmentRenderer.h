#pragma once

#include "mesh/generated/meshtastic/mesh.pb.h"
#include "mesh/generated/meshtastic/telemetry.pb.h"
#include <OLEDDisplay.h>

namespace graphics
{
namespace EnvironmentRenderer
{

// Return false when the original telemetry layout should render the measurements.
bool drawWeatherMetrics(OLEDDisplay *display, const meshtastic_Telemetry &telemetry, const meshtastic_MeshPacket &packet,
                        int16_t x, int16_t y);

} // namespace EnvironmentRenderer
} // namespace graphics

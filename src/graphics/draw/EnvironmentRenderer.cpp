#include "configuration.h"

#if HAS_SCREEN && BASEUI_HAS_WEATHER
#include "EnvironmentRenderer.h"
#include "MeshService.h"
#include "NodeDB.h"
#include "graphics/ScreenFonts.h"
#if BASEUI_HAS_WEATHER_IDLE
#include "graphics/Screen.h"
#endif
#include "graphics/SharedUIDisplay.h"
#include "modules/Telemetry/UnitConversions.h"
#include <pb_common.h>

namespace graphics
{
namespace EnvironmentRenderer
{

constexpr uint8_t weatherThermometerWidth = 8;
constexpr uint8_t weatherThermometerHeight = 17;
static const uint8_t weatherThermometer[] PROGMEM = {0x18, 0x24, 0x24, 0x2c, 0x2c, 0x2c, 0x2c, 0x2c, 0x2c,
                                                     0x5a, 0x99, 0xbd, 0xbd, 0xbd, 0x99, 0x42, 0x3c};

constexpr uint8_t weatherHumidityWidth = 9;
constexpr uint8_t weatherHumidityHeight = 12;
static const uint8_t weatherHumidity[] PROGMEM = {0x10, 0x00, 0x10, 0x00, 0x28, 0x00, 0x28, 0x00, 0x44, 0x00, 0x44, 0x00,
                                                  0x82, 0x00, 0x82, 0x00, 0x01, 0x01, 0x01, 0x01, 0x82, 0x00, 0x7c, 0x00};

// Pixel adaptation of Those Icons / Flaticon: https://www.flaticon.com/free-icon/barometer_481430
constexpr uint8_t weatherPressureWidth = 12;
constexpr uint8_t weatherPressureHeight = 12;
static const uint8_t weatherPressure[] PROGMEM = {0xf0, 0x00, 0x0c, 0x03, 0x62, 0x04, 0x02, 0x04, 0x01, 0x08, 0x63, 0x0c,
                                                  0x61, 0x08, 0x61, 0x08, 0x62, 0x04, 0x92, 0x04, 0x90, 0x00, 0x60, 0x00};

static bool hasOnlyWeatherMetrics(const meshtastic_EnvironmentMetrics &metrics)
{
    if (!metrics.has_temperature && !metrics.has_relative_humidity && !metrics.has_barometric_pressure)
        return false;

    // Inspect presence flags so new telemetry fields also retain the general-purpose layout.
    pb_field_iter_t field;
    if (pb_field_iter_begin_const(&field, &meshtastic_EnvironmentMetrics_msg, &metrics)) {
        do {
            if (field.tag > meshtastic_EnvironmentMetrics_barometric_pressure_tag && PB_HTYPE(field.type) == PB_HTYPE_OPTIONAL &&
                field.pSize && *static_cast<bool *>(field.pSize))
                return false;
        } while (pb_field_iter_next(&field));
    }
    return true;
}

bool drawWeatherMetrics(OLEDDisplay *display, const meshtastic_Telemetry &telemetry, const meshtastic_MeshPacket &packet,
                        int16_t x, int16_t y)
{
    const auto &metrics = telemetry.variant.environment_metrics;
    if (display->width() != 128 || display->height() != 64 || graphics::currentResolution != graphics::ScreenResolution::Low ||
        FONT_HEIGHT_LARGE != 29 || FONT_HEIGHT_MEDIUM != 20 || FONT_HEIGHT_SMALL != 14 || !hasOnlyWeatherMetrics(metrics))
        return false;

    const NodeNum sender = getFrom(&packet);
    const bool local = sender == nodeDB->getNodeNum();
    const auto node = nodeDB->getMeshNode(sender);
    const String source = (node && nodeInfoLiteHasUser(node) && node->short_name[0]) ? node->short_name : "???";
    const bool fahrenheit = moduleConfig.telemetry.environment_display_fahrenheit;
    const String temperature =
        String(fahrenheit ? UnitConversions::CelsiusToFahrenheit(metrics.temperature) : metrics.temperature, 1);
    const String humidity = String(metrics.relative_humidity, 0);
    const String pressure = String(metrics.barometric_pressure, 0);
    const char *unit = fahrenheit ? "°F" : "°C";
    display->setFont(FONT_MEDIUM);
    const int unitWidth = display->getStringWidth(unit);
    const int humidityWidth = display->getStringWidth(humidity);
    const bool lowerValuesFit = (!metrics.has_relative_humidity || humidityWidth <= 23) &&
                                (!metrics.has_barometric_pressure || display->getStringWidth(pressure) <= 49);
    display->setFont(FONT_LARGE);
    const int temperatureWidth = display->getStringWidth(temperature);
    display->setFont(FONT_SMALL);
    // Keep out-of-range values and wider localized fonts readable in the original layout.
    if (!lowerValuesFit || (metrics.has_temperature && 25 + temperatureWidth + 3 + unitWidth > 128) ||
        (!local && display->getStringWidth(source) > 28))
        return false;

#if BASEUI_HAS_WEATHER_IDLE
    const bool idle = screen && screen->isWeatherIdle();
#else
    const bool idle = false;
#endif
    // Use the clock's dark header style for the weather icon layout.
    display->clear();
    graphics::drawCommonHeader(display, x, y, local ? "" : source.c_str(), true, false, true);
    const int temperatureY = y + FONT_HEIGHT_SMALL + BASEUI_HEADER_MARGIN + 3;

    // Keep each reading in its own slot; absent measurements must not appear as zero.
    if (metrics.has_temperature) {
        display->drawXbm(x + 5, temperatureY, weatherThermometerWidth, weatherThermometerHeight, weatherThermometer);
        display->setFont(FONT_LARGE);
        display->drawString(x + 25, temperatureY - 5, temperature);
        display->setFont(FONT_MEDIUM);
        display->drawString(x + 25 + temperatureWidth + 3, temperatureY - 1, unit);
    }
    const int lowerY = y + 39;
    if (metrics.has_relative_humidity) {
        display->drawXbm(x + 5, lowerY + 3, weatherHumidityWidth, weatherHumidityHeight, weatherHumidity);
        display->setFont(FONT_MEDIUM);
        display->drawString(x + 25, lowerY, humidity);
        display->setFont(FONT_SMALL);
        display->drawString(x + 26 + humidityWidth, lowerY + 3, "%");
    }
    if (metrics.has_barometric_pressure) {
        display->drawXbm(x + 64, lowerY + 3, weatherPressureWidth, weatherPressureHeight, weatherPressure);
        display->setFont(FONT_MEDIUM);
        display->drawString(x + 79, lowerY, pressure);
        display->setFont(FONT_SMALL);
        display->drawString(x + 108, lowerY + 12, "hPa");
    }
    display->setFont(FONT_SMALL);
    if (!local) {
        const uint32_t ageSecs = service->GetTimeSinceMeshPacket(&packet);
        const String age = (ageSecs > 864000) ? "?"
                           : (ageSecs > 3600) ? String(ageSecs / 3600) + "h"
                           : (ageSecs > 60)   ? String(ageSecs / 60) + "m"
                                              : String(ageSecs) + "s";
        display->drawString(x + 25, lowerY + 12, age);
    }
    if (!idle)
        graphics::drawCommonFooter(display, x, y);
    return true;
}

} // namespace EnvironmentRenderer
} // namespace graphics
#endif

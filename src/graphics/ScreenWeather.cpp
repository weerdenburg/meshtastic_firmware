#include "configuration.h"

#if HAS_SCREEN && BASEUI_HAS_WEATHER_IDLE
#include "PowerStatus.h"
#include "Screen.h"
#include "draw/NotificationRenderer.h"
#include "draw/UIRenderer.h"
#include "modules/Telemetry/EnvironmentTelemetry.h"
#include <algorithm>

namespace graphics
{
extern std::vector<MeshModule *> moduleFrames;

bool Screen::isWeatherIdleEnabled() const
{
#if defined(USE_SSD1306) && HAS_TELEMETRY && HAS_SENSOR && !MESHTASTIC_EXCLUDE_ENVIRONMENTAL_SENSOR &&                           \
    !defined(MESHTASTIC_LOCKDOWN)
    if (!useDisplay || !dispdev || dispdev->width() != 128 || dispdev->height() != 64 ||
        !moduleConfig.telemetry.environment_screen_enabled || !powerStatus || !powerStatus->isInitialized() ||
        config.device.role != meshtastic_Config_DeviceConfig_Role_CLIENT || config.power.is_power_saving)
        return false;

    // Match the common header's USB plug and charging-bolt status, including its 101 sentinel.
    const int chargePercent = powerStatus->getBatteryChargePercent();
    return powerStatus->getHasUSB() || chargePercent == 101 || (chargePercent < 100 && powerStatus->getIsCharging());
#else
    return false;
#endif
}

bool Screen::setWeatherIdle(bool idle)
{
    if (idle && isWeatherIdleEnabled() && screenOn && showingNormalScreen && ui) {
#if HAS_TELEMETRY && HAS_SENSOR && !MESHTASTIC_EXCLUDE_ENVIRONMENTAL_SENSOR
        if (environmentTelemetryModule && !isInteractionBusy()) {
            for (size_t frame = 0; frame < moduleFrames.size(); ++frame) {
                if (!environmentTelemetryModule->ownsFrame(moduleFrames[frame]))
                    continue;
                if (ui->getUiState()->currentFrame != frame) {
                    ui->switchToFrame(frame);
                    setFastFramerate();
                }
                // Keep notifications visible, but omit navigation while the room display is idle.
                static OverlayCallback idleOverlays[] = {NotificationRenderer::drawBannercallback};
                ui->setOverlays(idleOverlays, 1);
                if (!weatherIdle) {
                    // Dim temporarily; keep the user's saved brightness for normal interaction.
                    dispdev->setBrightness(std::min<uint8_t>(brightness, 16));
                    weatherIdle = true;
                }
                return true;
            }
        }
#endif
    }

    if (weatherIdle) {
        weatherIdle = false;
        dispdev->setBrightness(brightness);
        if (showingNormalScreen) {
            static OverlayCallback overlays[] = {UIRenderer::drawNavigationBar, NotificationRenderer::drawBannercallback};
            ui->setOverlays(overlays, 2);
            UIRenderer::notifyScreenWoke();
        }
    }
    return false;
}

} // namespace graphics
#endif

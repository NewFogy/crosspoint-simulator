#include "HalPowerManager.h"

#include <cstdlib>

#include "HalGPIO.h"
#include "SimulatorLifecycle.h"

HalPowerManager powerManager;

void HalPowerManager::begin() {}
void HalPowerManager::startDeepSleep(HalGPIO &gpio,
                                     bool wakeOnHeldButton) const {
  if (wakeOnHeldButton)
    SimulatorLifecycle::rebootAsPowerWake();
  gpio.startDeepSleep();
}
#if FREEINK_DEVICE_PICCO
bool HalPowerManager::holdWhileUsbPowered(
    HalGPIO & /*gpio*/, void (* /*onStatus*/)(bool, uint16_t)) const {
  // No charger model: keep the existing host sleep/wake path available.
  return false;
}
#endif
void HalPowerManager::setPowerSaving(bool enable) {}
// Full unless CROSSPOINT_SIM_BATTERY=<0-100> says otherwise, so a script can
// test the low-battery paths.
uint16_t HalPowerManager::getBatteryPercentage() const {
  const char *value = std::getenv("CROSSPOINT_SIM_BATTERY");
  if (!value || !*value)
    return 100;
  const long percent = std::strtol(value, nullptr, 10);
  return static_cast<uint16_t>(percent < 0 ? 0
                                           : (percent > 100 ? 100 : percent));
}
bool HalPowerManager::readBatteryPercentage(uint16_t &percent) const {
  percent = getBatteryPercentage();
  return true;
}

HalPowerManager::Lock::Lock() {}
HalPowerManager::Lock::~Lock() {}

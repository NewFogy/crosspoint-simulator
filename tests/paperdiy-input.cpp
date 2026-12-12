#ifdef NDEBUG
#undef NDEBUG
#endif

#include <BoardConfig.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <HalTiltSensor.h>
#include <SDL.h>
#include <SimulatorLifecycle.h>

#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdlib>

GfxRenderer renderer;
std::atomic<bool> quitRequested{false};
namespace SimulatorLifecycle {
WakeReason consumeWakeReason() { return WakeReason::None; }
[[noreturn]] void rebootAsPowerWake() { std::abort(); }
void setExitCode(int) {}
} // namespace SimulatorLifecycle

static int presses[7] = {};
static int clicks = 0;
static int maskedLeaks = 0;
static bool masking = false;
static void frame() {
  gpio.beginFrame();
  gpio.update();
  for (int i = 0; i < 7; ++i)
    presses[i] += gpio.wasPressed(i);
  clicks += gpio.wasPowerClicked();
  if (masking)
    maskedLeaks += gpio.wasAnyPressed() + gpio.wasAnyReleased();
  assert(!gpio.wasCapacitivePagePressed());
}
static void until(unsigned long time) {
  while (millis() < time) {
    SDL_Delay(1);
    frame();
  }
}
static void key(SDL_Scancode code, bool down) {
  SDL_Event event{};
  event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
  event.key.keysym.scancode = code;
  assert(SDL_PushEvent(&event) == 1);
  frame();
}
static void mouse(int type, int x, int y) {
  SDL_Event event{};
  event.type = type;
  event.button.button = SDL_BUTTON_LEFT;
  event.button.x = x;
  event.button.y = y;
  assert(SDL_PushEvent(&event) == 1);
  frame();
}

int main() {
  assert(SDL_Init(SDL_INIT_EVENTS | SDL_INIT_TIMER) == 0);
  // Left, Right and Home are not scripted on purpose: the board has no such
  // keys.
  setenv("CROSSPOINT_SIM_INPUT_SCRIPT",
         "20:BACK;120:ENTER;220:UP;320:DOWN;420:LEFT;520:RIGHT;620:POWER;"
         "900:P:200;1500:P:3100;5000:UP:100;5300:BACK:1100;6600:DOWN:100;"
         "6900:DOWN:100;7400:UP:100;7700:BACK:100",
         1);
  gpio.begin();
  halClock.begin();
  halTiltSensor.begin();

  // Identity and capabilities mirror the SDK profile.
  assert(BoardConfig::isPaperDiy() && FREEINK_DEVICE_PAPERDIY == 1);
  assert(!BoardConfig::isPaperMono() && !FREEINK_MCU_C3 && !FREEINK_CAP_HAPTIC);
  assert(!FREEINK_CAP_TOUCH && !FREEINK_CAP_FRONTLIGHT &&
         !FREEINK_CAP_WARMLIGHT);
  assert(BoardConfig::ACTIVE.inputStyle ==
         BoardConfig::InputStyle::DigitalTwoButton);
  assert(BoardConfig::ACTIVE.displayController ==
         BoardConfig::DisplayController::LgfxEpd);
  assert(BoardConfig::ACTIVE.touch.controller ==
         BoardConfig::TouchController::None);
  // The firmware reads the build default for the screen orientation from here
  // too.
  assert(PAPERDIY_FLIPPED == 1);
  // The layout is turned 180 degrees from the factory one, as in the SDK.
  assert(BoardConfig::ACTIVE.input.up == 3 &&
         BoardConfig::ACTIVE.input.down == 4);
  assert(!gpio.hasTouch() && !gpio.hasHomeKey() && !gpio.hasToggleSwitch());
  assert(!gpio.isXteinkDevice() && gpio.coldBootImpliesPowerButton());

  // 960x540 landscape, one bit per pixel.
  assert(HalDisplay::DISPLAY_WIDTH == 960 && HalDisplay::DISPLAY_HEIGHT == 540);
  assert(HalDisplay::DISPLAY_WIDTH_BYTES == 120);
  assert(HalDisplay::BUFFER_SIZE == 64800);
  assert(BoardConfig::ACTIVE.displayWidth == HalDisplay::DISPLAY_WIDTH);
  assert(BoardConfig::ACTIVE.displayHeight == HalDisplay::DISPLAY_HEIGHT);

  // No frontlight, no RTC, no tilt sensor.
  assert(!BoardConfig::hasPwmFrontlight() && !BoardConfig::hasI2cFrontlight());
  assert(!HalFrontlight::getInstance().present());
  uint8_t hour, minute;
  assert(!halClock.isAvailable() && !halClock.getTime(hour, minute));
  assert(!halTiltSensor.isAvailable());

  // Scripted keys reach the same state as real ones; Left and Right do not
  // exist.
  frame();
  until(40);
  assert(gpio.isPressed(HalGPIO::BTN_BACK));
  until(140);
  assert(gpio.isPressed(HalGPIO::BTN_CONFIRM));
  until(240);
  assert(gpio.isPressed(HalGPIO::BTN_UP));
  until(340);
  assert(gpio.isPressed(HalGPIO::BTN_DOWN));
  until(640);
  assert(gpio.isPowerButtonDown() && !gpio.isPressed(HalGPIO::BTN_POWER));
  until(760);
  assert(!gpio.isPowerButtonDown());
  for (int button : {HalGPIO::BTN_BACK, HalGPIO::BTN_CONFIRM, HalGPIO::BTN_UP,
                     HalGPIO::BTN_DOWN})
    assert(presses[button] == 1);
  // The power button is not a logical key here: the firmware sees a click.
  assert(presses[HalGPIO::BTN_POWER] == 0 && clicks == 1);
  for (int button : {HalGPIO::BTN_LEFT, HalGPIO::BTN_RIGHT})
    assert(presses[button] == 0 && !gpio.isPressed(button));

  // Keyboard Left and Right are ignored too.
  for (auto code : {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT}) {
    key(code, true);
    assert(!gpio.wasAnyPressed());
    key(code, false);
    assert(!gpio.wasAnyReleased());
  }

  // A touch-less board reports no touch from the mouse either.
  float x, y;
  mouse(SDL_MOUSEBUTTONDOWN, 100, 100);
  assert(!gpio.wasTouchDown(x, y));
  mouse(SDL_MOUSEBUTTONUP, 100, 100);
  assert(!gpio.wasTouchTap(x, y));

  // A short press is one click, on release (script: P down 900 to 1100).
  until(1000);
  assert(gpio.isPowerButtonDown() && clicks == 1);
  until(1200);
  assert(clicks == 2 && !gpio.isPowerButtonDown());
  assert(!gpio.takePowerHoldReached());

  // A 3 second hold asks for sleep once, and letting go is not a click
  // (script: P down 1500 to 4600).
  until(4400);
  assert(!gpio.takePowerHoldReached());
  until(4700);
  assert(gpio.takePowerHoldReached() && !gpio.takePowerHoldReached());
  assert(clicks == 2 && !gpio.isPowerButtonDown());

  // Side key feedback: a tap starts a press (script: UP down 5000 to 5100).
  gpio.takeSideKeyFeedback();
  until(5050);
  HalGPIO::KeyFeedback fb = gpio.takeSideKeyFeedback();
  assert(fb.pressStarted && !fb.holdReached && !fb.longReached);
  until(5200);
  assert(!gpio.takeSideKeyFeedback().pressStarted);
  // Back is already a hold, and Home follows a second later (BACK down 5300 to
  // 6400).
  until(5350);
  fb = gpio.takeSideKeyFeedback();
  assert(fb.pressStarted && fb.holdReached && !fb.longReached);
  until(6350);
  fb = gpio.takeSideKeyFeedback();
  assert(fb.longReached && !fb.pressStarted);

  // A masked board hides every key from the firmware but still reports the raw
  // press (script: DOWN down 6600 to 6700, then again 6900 to 7000).
  until(6550);
  gpio.setInputMasked(true);
  masking = true;
  until(6650);
  assert(!gpio.isPressed(HalGPIO::BTN_DOWN) && maskedLeaks == 0);
  assert(gpio.takeSideKeyFeedback().pressStarted);
  until(6800);
  assert(maskedLeaks == 0 && presses[HalGPIO::BTN_DOWN] == 1);
  gpio.setInputMasked(false);
  masking = false;
  until(6950);
  assert(gpio.isPressed(HalGPIO::BTN_DOWN));
  until(7100);
  assert(presses[HalGPIO::BTN_DOWN] == 2);

  // Swapped keys (the screen was turned): the top key stands for the other
  // logical key, and a held key trades Back for Confirm. Script: UP tap at
  // 7400, BACK tap at 7700.
  until(7350);
  gpio.setKeysSwapped(true);
  const int upBefore = presses[HalGPIO::BTN_UP];
  const int downBefore = presses[HalGPIO::BTN_DOWN];
  const int backBefore = presses[HalGPIO::BTN_BACK];
  const int confirmBefore = presses[HalGPIO::BTN_CONFIRM];
  until(7550);
  assert(presses[HalGPIO::BTN_DOWN] == downBefore + 1);
  assert(presses[HalGPIO::BTN_UP] == upBefore);
  until(7850);
  assert(presses[HalGPIO::BTN_CONFIRM] == confirmBefore + 1);
  assert(presses[HalGPIO::BTN_BACK] == backBefore);
  gpio.setKeysSwapped(false);

  // USB power is present by default, and a script can take it away.
  unsetenv("CROSSPOINT_SIM_USB");
  assert(gpio.isUsbConnected());
  setenv("CROSSPOINT_SIM_USB", "0", 1);
  assert(!gpio.isUsbConnected());
  setenv("CROSSPOINT_SIM_USB", "1", 1);
  assert(gpio.isUsbConnected());
  unsetenv("CROSSPOINT_SIM_USB");

  // The status LED exists on this board.
  assert(gpio.setStatusLed(true) && gpio.setStatusLed(false));

  SDL_Quit();
  std::puts(
      "PaperDIY geometry, capabilities, keys, clock and missing touch passed");
}

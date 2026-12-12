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
static void frame() {
  gpio.beginFrame();
  gpio.update();
  for (int i = 0; i < 7; ++i)
    presses[i] += gpio.wasPressed(i);
  clicks += gpio.wasPowerClicked();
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
         "20:BACK;120:ENTER;220:UP;320:DOWN;420:LEFT;520:RIGHT;620:POWER", 1);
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

  // A short press is one click, on release.
  const int clicksBefore = clicks;
  key(SDL_SCANCODE_P, true);
  assert(gpio.isPowerButtonDown() && clicks == clicksBefore);
  until(millis() + 200);
  key(SDL_SCANCODE_P, false);
  assert(clicks == clicksBefore + 1 && !gpio.isPowerButtonDown());
  assert(!gpio.takePowerHoldReached());

  // A 3 second hold asks for sleep once, and letting go is not a click.
  key(SDL_SCANCODE_P, true);
  until(millis() + 2900);
  assert(!gpio.takePowerHoldReached());
  until(millis() + 300);
  assert(gpio.takePowerHoldReached() && !gpio.takePowerHoldReached());
  key(SDL_SCANCODE_P, false);
  assert(clicks == clicksBefore + 1);

  // Side key feedback: a tap starts a press, and Back/Confirm are already holds.
  gpio.takeSideKeyFeedback();
  key(SDL_SCANCODE_UP, true);
  HalGPIO::KeyFeedback fb = gpio.takeSideKeyFeedback();
  assert(fb.pressStarted && !fb.holdReached && !fb.longReached);
  key(SDL_SCANCODE_UP, false);
  assert(!gpio.takeSideKeyFeedback().pressStarted);
  key(SDL_SCANCODE_ESCAPE, true);
  fb = gpio.takeSideKeyFeedback();
  assert(fb.pressStarted && fb.holdReached && !fb.longReached);
  until(millis() + 1100);
  fb = gpio.takeSideKeyFeedback();
  assert(fb.longReached && !fb.pressStarted);
  key(SDL_SCANCODE_ESCAPE, false);

  // A masked board hides every key from the firmware but still reports the raw press.
  gpio.setInputMasked(true);
  key(SDL_SCANCODE_DOWN, true);
  assert(!gpio.isPressed(HalGPIO::BTN_DOWN) &&
         !gpio.wasPressed(HalGPIO::BTN_DOWN) && !gpio.wasAnyPressed());
  assert(gpio.takeSideKeyFeedback().pressStarted);
  key(SDL_SCANCODE_DOWN, false);
  assert(!gpio.wasReleased(HalGPIO::BTN_DOWN) && !gpio.wasAnyReleased());
  gpio.setInputMasked(false);
  key(SDL_SCANCODE_DOWN, true);
  assert(gpio.isPressed(HalGPIO::BTN_DOWN) && gpio.wasPressed(HalGPIO::BTN_DOWN));
  key(SDL_SCANCODE_DOWN, false);

  // The status LED exists on this board.
  assert(gpio.setStatusLed(true) && gpio.setStatusLed(false));

  SDL_Quit();
  std::puts(
      "PaperDIY geometry, capabilities, keys, clock and missing touch passed");
}

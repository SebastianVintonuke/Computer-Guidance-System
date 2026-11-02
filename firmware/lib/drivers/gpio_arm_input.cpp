#include "gpio_arm_input.h"

#include <Arduino.h>

void GpioArmInput::begin() { pinMode(pin_, INPUT_PULLUP); }

bool GpioArmInput::closed() { return digitalRead(pin_) == LOW; }

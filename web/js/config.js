// Gamepad mapping for the Thrustmaster T.16000M FCS.
// Axis numbers vary by browser and OS: open the Axis monitor in the app,
// move each control, and update these indices to match.
export const AXES = {
  roll: 0,      // stick left/right
  pitch: 1,     // stick forward/back (forward = negative)
  throttle: 2,  // throttle slider (forward = negative)
  twist: 5,     // twist rudder
};

export const BUTTONS = {
  trigger: 0,     // fire guns (needs GUNS ARM)
  modeToggle: 1,  // switch Manual / Fly-by-wire
  mission: 2,     // run the scripted mission
};

export const DEADZONE = 0.06;
export const INVERT_THROTTLE = true;  // slider forward reads -1 on most setups

export const SEND_HZ = 50;            // commands per second to the Nano
export const ATTRACT_AFTER_MS = 60000; // idle time before attract mode

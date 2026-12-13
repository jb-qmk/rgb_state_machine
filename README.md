# RGB State Machine

**Independent indications. Shared RGB LEDs.**

A QMK Community Module that lets independent firmware features share the same RGB Matrix LEDs without coordinating their
states or animations.

The same physical `KC_ENTER` key can be green while chat mode is active, red when used as a mouse button on another
layer, blink while a macro is being recorded, and briefly flash on a keypress. Each feature controls its own token
independently of the others. When an indication ends, the remaining indications continue with their own states and
animations.

**The four features do not need to turn each other's tokens off, save previous colours, restore them, or restart their
animations. Each feature manages only its own state** (see timelines below)

**And on top of that, each indication can have its own colour animation**

---

A token can control one key or an entire functional group. Several tokens can share any of those keys. Wherever no
visible token supplies a colour, the normal RGB Matrix effect remains visible.

![Four independent state machines sharing KC_ENTER](doc/shared-key.svg)

## Key features

- **Independent indications** — several tokens may share a key without knowing about each other.
- **Token-based API** — allocate an indication once, control it whenever needed.
- **Transparent overlay** — an indication that is off draws nothing. Black is a colour; off is not black.
- **Keys selected by keycode** — the module finds every key that currently produces the keycode, on the layers that
  are active right now, and follows layer changes.
- **Keys selected by position** — for indications tied to a physical key, such as a battery gauge or "the key I just
  pressed".
- **Colour animations** — a list of HSV points, interpolated over time: constant colours, fades, pulses, hue sweeps.
- **Follows the keyboard brightness** — indications dim and brighten together with the backlight.
- **No hardware knowledge** — positions and LEDs come from QMK; the module works with any RGB Matrix keyboard.

## How it works

```
 Operations on a token:
 - on
 - off
 - flash: once, then off
 - blink: n pulses, then off
 token: chat mode ----> [ visibility ] [ animation ] ----> keys producing KC_ENTER ----+
                                                                                       |
 token: mouse keys ---> [ visibility ] [ animation ] ----> keys producing MS_BTN1.. ---+---> overlay
                                                                                       |        |
 token: key press ----> [ visibility ] [ animation ] ----> one physical key -----------+        v
                                                                                        RGB Matrix effect
```

Every token is an independent state machine with two orthogonal parts:

- **visibility** decides *whether* the token draws: steadily, for one flash, for a number of blinks, or not at all;
- the **animation** decides *which colour* it draws while it is visible.

On every RGB Matrix frame the module draws the visible tokens over the frame the effect has just rendered. A token that
is off, or in the transparent phase of a blink, does not touch its keys at all.

### Transparency

At any moment a token either provides a colour or provides nothing.

`(0, 0, 0)` is a valid colour: a visible token whose animation reaches V = 0 paints its keys black. A token that is off
paints nothing, and its keys show the RGB Matrix effect, or another token.

The module never clears the background and never restores colours itself.

### Several tokens on one key

Tokens and keys are many-to-many: one token may cover many keys, and one key may be covered by many tokens.

When several visible tokens cover the same key, **the token allocated last wins**. Colours are not mixed. The decision
is made per key, so a token that loses one key keeps all its other keys.

| Token A (allocated first) | Token B (allocated later) | The shared key shows |
|---------------------------|---------------------------|----------------------|
| off                       | off                       | RGB Matrix effect    |
| colour A                  | off                       | colour A             |
| off                       | colour B                  | colour B             |
| colour A                  | colour B                  | colour B             |
| black                     | off                       | black                |
| blink, transparent phase  | colour B                  | colour B             |
| colour A                  | blink, transparent phase  | colour A             |

### Example: four independent indications on KC_ENTER

Consider four tokens, allocated in this order:

- **Chat mode:** green while chat mode is active, selecting `KC_ENTER` by keycode.
- **as mouse button:** red on the same physical key while another layer assigns it a mouse-button function.
- **Macro recording:** orange pulses on the physical key while recording a macro.
- **Keypress:** short grey flashes, using a position token to indicate a pressed key.

![Timeline of four independent indications sharing KC_ENTER](doc/shared-key-timeline.svg)

The green track represents the chat token's state, which stays on even while the physical key is assigned to the mouse
button. While that layer is active the chat token does not select this key. The recording pulses and short flashes can
still cover it. The flashes at state transitions illustrate feedback on the shared key; the caller can explicitly
trigger such feedback there, or a keypress token can flash the position that was actually pressed.

When a flash ends, the key shows whichever other indication is applicable at that moment. When the macro recording
indication ends, the mouse-button indication continues. Returning to the original layer reveals the still-active chat
mode indication without restarting it. Only when no token draws on this key does the normal RGB Matrix effect take over.

The four features do not need to turn each other's tokens off, save previous colours, restore them, or restart their
animations. Each feature manages only its own state.

And on top of that, each indication can have its own colour animation.

## Installation

Requires QMK with Community Modules (API 1.1.0 or newer) and RGB Matrix enabled on the keyboard.

Add the module to your QMK firmware repository or External Userspace:

```bash
git submodule add https://github.com/jb-qmk/rgb_state_machine.git modules/jbanaszczyk/rgb_state_machine
```

Enable it in `keyboard.json`, `info.json` or `keymap.json`:

```json
{
  "modules": [
    "jbanaszczyk/rgb_state_machine"
  ]
}
```

There is nothing to initialise. Allocate tokens, for example in `keyboard_post_init_user()`, and start using them.

## Usage

### Step 1: Describe the colour

An animation is a list of HSV points and a period:

```c
#include "rgb_state_machine.h"

RGB_STATES_ANIMATION(chat_green, 0, {HSV_GREEN});
RGB_STATES_ANIMATION(warning, 1000, {HSV_YELLOW}, {HSV_RED});
```

The first one is a constant green. The second one moves between yellow and red; see [Animations](#animations).

### Step 2: Allocate a token

A token selects its keys either by keycode or by position.

**By keycode.** The token covers every key that currently produces one of the listed keycodes:

```c
RGB_STATES_KEYCODES(chat_keys, KC_ENTER);
RGB_STATES_KEYCODES(mouse_keys, MS_BTN1, MS_BTN2, MS_BTN3, MS_UP, MS_DOWN, MS_LEFT, MS_RGHT);

static rgb_states_token_t chat_token;
static rgb_states_token_t mouse_token;
void keyboard_post_init_user(void) {
    chat_token  = rgb_states_allocate_keycodes(&chat_keys, &chat_green);
    mouse_token = rgb_states_allocate_keycodes(&mouse_keys, &warning);
}
```

**By position.** The token covers one physical key, whatever the layers are doing:

```c
static rgb_states_token_t battery_token;

void keyboard_post_init_user(void) {
    battery_token = rgb_states_allocate_position((keypos_t){.row = 0, .col = 1}, &chat_green);
}
```

`RGB_STATES_ANIMATION` and `RGB_STATES_KEYCODES` define `static const` objects and count their elements themselves. The
module keeps pointers to them, so they must exist for the whole lifetime of the firmware; defining them at file scope
with these macros guarantees that. Do not mark them `PROGMEM`.

Tokens are allocated once and never released. If allocation fails, it returns `RGB_STATES_TOKEN_NONE`; every operation
on that token does nothing, so the caller does not need to check, and may check if it has a fallback.

Allocation fails when:

- all `RGB_STATES_MAX_TOKENS` tokens are taken;
- the keycode list is missing or empty;
- the animation is missing or has no points.

### Step 3: Control the token

| Operation                                            | Effect                                                 |
|------------------------------------------------------|--------------------------------------------------------|
| `rgb_states_on(token)`                               | Show steadily.                                         |
| `rgb_states_off(token)`                              | Show nothing.                                          |
| `rgb_states_flash(token)`                            | Show once for the default duration, then nothing.      |
| `rgb_states_flash_with(token, duration_ms)`          | Show once for a custom duration, then nothing.         |
| `rgb_states_blink(token, count)`                     | Show `count` times using default timing, then nothing. |
| `rgb_states_blink_with(token, count, on_ms, off_ms)` | Show `count` times using custom timing, then nothing.  |
| `rgb_states_set_position(token, position)`           | Move a position token to another key.                  |

All durations are in milliseconds.

- Each operation replaces the previous operation on that token and affects no other token.
- `rgb_states_on()` on a token that is already on changes nothing, so it is safe to call it repeatedly while a state
  lasts; the animation keeps running.
- Flash and blink always start from the beginning, also when called during a flash or blink.
- A `count` of 0 means the largest count, 65535: the longest blink. A duration of 0 turns the token off. A positive
  duration shorter than one tick counts as one tick.
- There is no endless blink. Blinking is designed as a reaction to an event; use `rgb_states_on()` with a looping
  animation for a state that lasts.
- `rgb_states_set_position()` does nothing on a keycode token. A position outside the matrix, or a key without an LED,
  is not an error: the token simply draws nothing.

### Example: an ongoing state

```c
void housekeeping_task_user(void) {
    if (chat_mode_is_active()) {
        rgb_states_on(chat_token);
    } else {
        rgb_states_off(chat_token);
    }
}
```

### Example: flash the key that was pressed

One position token, moved to the pressed key and flashed:

```c
RGB_STATES_ANIMATION(key_press_green, 0, {HSV_GREEN});
static rgb_states_token_t key_press_token;

void keyboard_post_init_user(void) {
    key_press_token = rgb_states_allocate_position((keypos_t){0}, &key_press_green);
}
bool pre_process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (record->event.pressed) {
        rgb_states_set_position(key_press_token, record->event.key);
        rgb_states_flash(key_press_token);
    }
    return true;
}
```

A position token covers one key at a time, so pressing the next key ends the flash on the previous one.

### Example: a battery level indicator

One way to display a battery level is a four-key gauge. Allocate four position tokens with individual colours: red,
orange, cyan and green. Turn on the first *n* tokens according to the battery level, and leave the rest transparent.
The positions below are examples; choose the appropriate physical keys for your keyboard.

```c
RGB_STATES_ANIMATION(gauge_red, 0, {HSV_RED});
RGB_STATES_ANIMATION(gauge_orange, 0, {HSV_ORANGE});
RGB_STATES_ANIMATION(gauge_cyan, 0, {HSV_CYAN});
RGB_STATES_ANIMATION(gauge_green, 0, {HSV_GREEN});

static rgb_states_token_t gauge[4];

void keyboard_post_init_user(void) {
    gauge[0] = rgb_states_allocate_position((keypos_t){.row = 1, .col = 1}, &gauge_red);
    gauge[1] = rgb_states_allocate_position((keypos_t){.row = 1, .col = 2}, &gauge_orange);
    gauge[2] = rgb_states_allocate_position((keypos_t){.row = 1, .col = 3}, &gauge_cyan);
    gauge[3] = rgb_states_allocate_position((keypos_t){.row = 1, .col = 4}, &gauge_green);
}

void show_battery_level(uint8_t percent) {
    uint8_t level = (percent + 24) / 25;
    for (uint8_t i = 0; i < 4; ++i) {
        if (i < level) {
            rgb_states_on(gauge[i]);
        } else {
            rgb_states_off(gauge[i]);
        }
    }
}
```

Call `show_battery_level()` with a battery percentage between 0 and 100. For example, 50% shows the red and orange
indicators; 100% shows all four. This is only an example of a display policy: the caller decides how to read the
battery, when to display its level, and when to switch the tokens off. No battery-specific API is required from this
module.

## Selecting keys by keycode

A keycode token follows the **effective keymap**: for every key the module asks QMK which layer is in effect at that
position, taking the whole layer stack, the default layer and `KC_TRNS` into account, and compares the keycode found
there with the token's list.

- If a keycode occurs at several positions, all of them are covered.
- A key that falls through `KC_TRNS` to a lower layer counts with the keycode it falls through to.
- `KC_NO` is not transparent: it blocks the layers below and matches nothing.
- If no key produces any of the keycodes at the moment, the token covers nothing. This is normal and not an error; the
  token keeps its visibility state and covers keys again as soon as the layers bring one back.
- Listing the same keycode twice covers its keys once.

The comparison uses the full 16-bit keycode. Tap-hold keys are not decoded: `LT(1, KC_ENT)` and `RSFT_T(KC_ENT)` are
not `KC_ENT`. To cover such a key, list its full keycode. The same applies to custom keycodes that act as another key.

The keys are looked up again only when the layer state or the default layer state has changed, not on every frame. A
change of layers is visible from the next frame.

## Animations

An animation is one or more HSV points. H, S and V are interpolated linearly between neighbouring points, all three at
once, and the points are spread evenly in time. All keys of a token show the same colour at the same moment.

How the list is played depends on the operation:

| Operation       | Playback                                                                                         |
|-----------------|--------------------------------------------------------------------------------------------------|
| flash and blink | Every lit phase plays the list once, from the first point to the last, stretched over the phase. |
| on              | The list loops. One loop takes `period_ms` and closes from the last point back to the first.     |

`period_ms` is used by `rgb_states_on()` only. With a single point the colour is constant and the period does not
matter. With several points and a period of 0, `rgb_states_on()` shows the first point.

```c
RGB_STATES_ANIMATION(solid, 0, {HSV_GREEN});
RGB_STATES_ANIMATION(fade_out, 0, {HSV_WHITE}, {0, 0, 0});
RGB_STATES_ANIMATION(pulse, 1500, {HSV_RED}, {0, 255, 60});
RGB_STATES_ANIMATION(sweep, 3000, {HSV_RED}, {HSV_GREEN}, {HSV_BLUE});
```

- `fade_out` with `rgb_states_flash_with(token, 300)`: white, fading to black over 300 ms, then nothing.
- `pulse` with `rgb_states_on(token)`: bright red, dim red and back, every 1.5 s.
- `sweep` with `rgb_states_on(token)`: red, green, blue and back to red, every 3 s.

The animation starts from its first point whenever the token is switched on, flashed or blinked. In a blink, every
pulse starts from the first point again. A change of layers does not restart it.

**Hue** is a circle of 256 steps and is interpolated along the shorter arc, across the 0/255 boundary if needed. When
the two hues are exactly opposite (128 steps apart) the hue increases.

When two hues are exactly opposite (128 steps apart), the hue increases. A closed two-point palette with opposite hues
therefore produces a full hue rotation. Use three or more points to describe other paths around the hue circle.

Timing is as fine as the RGB Matrix frame rate. Very short phases show only a frame or two of the animation.

### Brightness

The V of every colour is scaled by the current RGB Matrix brightness. Indications therefore dim together with the
backlight, disappear when the brightness is 0 and come back with it, and never exceed the brightness limit of the
keyboard. Modules that dim the keyboard when it is idle dim the indications too.

## When nothing is drawn

The module draws from QMK's RGB Matrix indicator hook and never calls the LED driver itself. When QMK does not run the
indicators, nothing is drawn: RGB Matrix switched off (`RM_TOGG`), the effect set to none, the keyboard suspended, or
the RGB timeout reached. The module does not switch RGB Matrix on, and does not replace the effect with a black
background.

Time keeps running meanwhile. A flash or blink that ends while RGB Matrix is off is over and is not replayed later; a
token that is on is still on when RGB Matrix comes back. Switching it off when its state ends is the caller's job.

## Order of drawing

Within the module, tokens are drawn in the order of allocation, so the last one wins.

Relative to other code, QMK calls the indicator hooks in this order: Community Modules in the order they are listed,
then the keyboard, then the user. A hook that runs later can overwrite what this module has drawn. Note that QMK stops
calling the remaining modules as soon as the indicator hook of one module returns `false`.

`rgb_matrix_indicators_user()` and `rgb_matrix_indicators_advanced_user()` remain free for the user's own code.

## Configuration

| Option                            | Default   | Meaning                                                                                                                                              |
|-----------------------------------|-----------|------------------------------------------------------------------------------------------------------------------------------------------------------|
| `RGB_STATES_MAX_TOKENS`           | 16        | Maximum number of tokens                                                                                                                             |
| `RGB_STATES_TICK_MS`              | 20        | How often timed tokens advance when nothing is drawn                                                                                                 |
| `RGB_STATES_DEFAULT_FLASH_MS`     | 120       | Duration of `rgb_states_flash()`                                                                                                                     |
| `RGB_STATES_DEFAULT_BLINK_ON_MS`  | 80        | Lit phase of `rgb_states_blink()`                                                                                                                    |
| `RGB_STATES_DEFAULT_BLINK_OFF_MS` | 120       | Transparent phase of `rgb_states_blink()`                                                                                                            |
| `RGB_STATES_NO_CIE`               | Undefined | Bypass CIE1931 brightness correction during HSV-to-RGB conversion. This may improve visibility with light-attenuating keycaps, such as ceramic ones. |

Tokens are allocated statically; the module does not use the heap. Each token stores one bit per LED of the keyboard
plus its state. Measured on a Keychron K1 Version 6 (87 LEDs, ARM): 36 bytes of RAM per token, and the firmware image
grew by about 1.5 KiB with the module and two indications in use.

## Limitations

- Keymaps changed at run time (Dynamic Keymap, VIA) are not tracked. The keys are looked up again only when the layer
  state changes.
- Tap-hold keys and other composite keycodes are matched by their full keycode only.
- A position token covers one position. A keycode token cannot be given a different keycode list later.
- All keys of a token share one colour and one phase.
- Not tested on split keyboards.

## Animation palettes

If visibility of HSV with low values is poor - consider using `#define RGB_STATES_NO_CIE` - it increases the usable
brightness range.

### Colour palette selection

The author conducted an informal and highly individual assessment of colour perception using light-attenuating ceramic
keycaps.

You will find results in `palettes/cerakey_palettes.h`. Probably can be useful with generic keycaps too.

Static colour visibility and the distinctiveness of colour transitions are two independent properties.

- Green, cyan and white provide the best static visibility.
- Red visibility is strongly affected by ambient lighting.
- Blue has poor static visibility but provides useful contrast in animations.
- Yellow and green, as well as cyan and white, are too similar to produce distinctive transitions.
- Saturation changes can be clearly visible even with nearly constant perceived brightness.
- Bypassing CIE1931 correction (`hsv_to_rgb_nocie()`) increases the usable brightness range.

The most useful animations:

| Transition                  | Distinctiveness (0–4) |
|-----------------------------|----------------------:|
| Red – Cyan                  |                     4 |
| Yellow – Red                |                     3 |
| Green – Blue                |                     3 |
| Blue – White                |                     3 |
| Red – White                 |                     2 |
| Green – White               |                     2 |
| Blue – Magenta              |                     2 |
| Green – variable brightness |                     2 |

The Green – White transition is particularly interesting because its perceived brightness remains nearly constant while
its colour changes, making it suitable for persistent state indications.

### Colour palette selection (PL)

Widoczność poszczególnych kolorów i wyrazistość przejść kolorystycznych to dwie niezależne właściwości.

- Zielony, cyan i biały zapewniają najlepszą widoczność statyczną.
- Czerwony jest silnie uzależniony od oświetlenia otoczenia.
- Niebieski jest słabo widoczny, ale dzięki temu stanowi użyteczny kontrast w animacjach.
- Żółty i zielony oraz cyan i biały są zbyt podobne, aby tworzyć wyraźne przejścia.
- Zmiana nasycenia może być dobrze widoczna nawet przy niemal stałej postrzeganej jasności.
- Pominięcie korekcji CIE1931 (`hsv_to_rgb_nocie()`) zwiększa użyteczny zakres jasności.

Najbardziej użyteczne animacje:

| Przebieg                    | Wyrazistość (0–4) |
|-----------------------------|------------------:|
| Red – Cyan                  |                 4 |
| Yellow – Red                |                 3 |
| Green – Blue                |                 3 |
| Blue – White                |                 3 |
| Red – White                 |                 2 |
| Green – White               |                 2 |
| Blue – Magenta              |                 2 |
| Green – variable brightness |                 2 |

Przejście Green – White jest szczególnie interesujące ze względu na niemal stałą postrzeganą jasność przy zmieniającej
się barwie. Nadaje się do sygnalizowania długotrwałych stanów.

### palettes usage

The supplied palettes can be used directly by including the optional header
and specifying the animation name and period in milliseconds:

```c
#include "palettes/cerakey_palettes.h"

CERAKEY_GREEN_BLUE(layer_lock_color, 4000);
```

The resulting animation can be used like any other animation defined with `RGB_STATES_ANIMATION`.

## Tests

The colour mathematics has a host test that needs only a C compiler and the QMK sources:

```bash
cd tests
make test
```

The QMK location is taken from `qmk env QMK_HOME`; set `QMK_HOME` to override it.

## Related

[LED State Machine](https://github.com/jb-qmk/led_state_machine) applies the same token idea to the physical status
LEDs of a keyboard. The two modules are independent.

## Acknowledgement

The idea of describing a colour animation as an interpolated HSV palette comes from Pascal Getreuer's
[PaletteFx](https://getreuer.info/posts/keyboards/palettefx/index.html). Only the idea is shared; this module contains
none of its code, palettes or API, and does not depend on it.

## License

Boost Software License 1.0 (`BSL-1.0`).

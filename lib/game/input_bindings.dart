import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'package:shared_preferences/shared_preferences.dart';

/// The rebindable actions. Escape, Enter and the Android back key stay fixed.
enum InputAction {
  jump('JUMP'),
  slam('SLAM'),
  pause('PAUSE');

  const InputAction(this.label);
  final String label;
}

/// Two keyboard slots and two gamepad slots per action, like the Windows version.
/// Gamepads reach Flutter on Android as key events (gameButton* keys; the d-pad
/// arrives as the arrow keys). Analog sticks are not delivered as keys.
class InputBindings {
  static const keySlots = 2;
  static const padSlots = 2;
  static const slots = keySlots + padSlots;

  static final _defaults = <InputAction, List<LogicalKeyboardKey?>>{
    InputAction.jump: [
      LogicalKeyboardKey.space,
      LogicalKeyboardKey.arrowUp,
      LogicalKeyboardKey.gameButtonA,
      null,
    ],
    InputAction.slam: [
      LogicalKeyboardKey.arrowDown,
      LogicalKeyboardKey.keyS,
      LogicalKeyboardKey.gameButtonB,
      null,
    ],
    InputAction.pause: [
      LogicalKeyboardKey.keyP,
      null,
      LogicalKeyboardKey.gameButtonStart,
      null,
    ],
  };

  static final _fixed = {
    LogicalKeyboardKey.escape,
    LogicalKeyboardKey.enter,
    LogicalKeyboardKey.numpadEnter,
    LogicalKeyboardKey.goBack,
    LogicalKeyboardKey.tab,
  };

  static final _dpad = {
    LogicalKeyboardKey.arrowUp: 'D-UP',
    LogicalKeyboardKey.arrowDown: 'D-DOWN',
    LogicalKeyboardKey.arrowLeft: 'D-LEFT',
    LogicalKeyboardKey.arrowRight: 'D-RIGHT',
  };

  static final _padNames = {
    LogicalKeyboardKey.gameButtonA: 'A',
    LogicalKeyboardKey.gameButtonB: 'B',
    LogicalKeyboardKey.gameButtonC: 'C',
    LogicalKeyboardKey.gameButtonX: 'X',
    LogicalKeyboardKey.gameButtonY: 'Y',
    LogicalKeyboardKey.gameButtonZ: 'Z',
    LogicalKeyboardKey.gameButtonStart: 'START',
    LogicalKeyboardKey.gameButtonSelect: 'BACK',
    LogicalKeyboardKey.gameButtonMode: 'MODE',
    LogicalKeyboardKey.gameButtonLeft1: 'LB',
    LogicalKeyboardKey.gameButtonRight1: 'RB',
    LogicalKeyboardKey.gameButtonLeft2: 'LT',
    LogicalKeyboardKey.gameButtonRight2: 'RT',
    LogicalKeyboardKey.gameButtonThumbLeft: 'L3',
    LogicalKeyboardKey.gameButtonThumbRight: 'R3',
    LogicalKeyboardKey.gameButton1: 'BTN1',
    LogicalKeyboardKey.gameButton2: 'BTN2',
    LogicalKeyboardKey.gameButton3: 'BTN3',
    LogicalKeyboardKey.gameButton4: 'BTN4',
    LogicalKeyboardKey.gameButton5: 'BTN5',
    LogicalKeyboardKey.gameButton6: 'BTN6',
    LogicalKeyboardKey.gameButton7: 'BTN7',
    LogicalKeyboardKey.gameButton8: 'BTN8',
    LogicalKeyboardKey.gameButton9: 'BTN9',
    LogicalKeyboardKey.gameButton10: 'BTN10',
    LogicalKeyboardKey.gameButton11: 'BTN11',
    LogicalKeyboardKey.gameButton12: 'BTN12',
    LogicalKeyboardKey.gameButton13: 'BTN13',
    LogicalKeyboardKey.gameButton14: 'BTN14',
    LogicalKeyboardKey.gameButton15: 'BTN15',
    LogicalKeyboardKey.gameButton16: 'BTN16',
  };

  final _map = <InputAction, List<LogicalKeyboardKey?>>{};

  /// Bumped on every change so the menus can rebuild their labels.
  final version = ValueNotifier(0);

  /// null until a key is pressed (touch only), then whether the last key came
  /// from a gamepad. Prompts and menu hints follow it.
  final padUsedLast = ValueNotifier<bool?>(null);

  /// Sees every key event, also those a menu button handles.
  bool observe(KeyEvent event) {
    if (event is KeyDownEvent) padUsedLast.value = isPadButton(event.logicalKey);
    return false;
  }

  InputBindings() {
    resetDefaults(save: false);
  }

  static bool isPadButton(LogicalKeyboardKey k) => _padNames.containsKey(k);
  static bool isFixed(LogicalKeyboardKey k) => _fixed.contains(k);

  /// Whether a key may go into the given slot: gamepad slots take buttons and the
  /// d-pad, keyboard slots take any other key that is not fixed.
  static bool fits(int slot, LogicalKeyboardKey k) {
    if (isFixed(k)) return false;
    return slot >= keySlots
        ? isPadButton(k) || _dpad.containsKey(k)
        : !isPadButton(k);
  }

  LogicalKeyboardKey? key(InputAction a, int slot) => _map[a]![slot];

  InputAction? actionFor(LogicalKeyboardKey k) {
    for (final e in _map.entries) {
      if (e.value.contains(k)) return e.key;
    }
    return null;
  }

  static String keyName(LogicalKeyboardKey? k, {bool pad = false}) {
    if (k == null) return '-';
    if (_padNames[k] case final name?) return name;
    if (pad && _dpad[k] != null) return _dpad[k]!;
    final label = k.keyLabel.isNotEmpty ? k.keyLabel : k.debugName ?? '?';
    return switch (k) {
      LogicalKeyboardKey.space => 'SPACE',
      LogicalKeyboardKey.arrowUp => 'UP',
      LogicalKeyboardKey.arrowDown => 'DOWN',
      LogicalKeyboardKey.arrowLeft => 'LEFT',
      LogicalKeyboardKey.arrowRight => 'RIGHT',
      _ => label.toUpperCase(),
    };
  }

  /// The first binding of an action for prompts, preferring the device used last.
  String promptFor(InputAction a) {
    final keys = _map[a]!;
    final order = padUsedLast.value == true ? [2, 3, 0, 1] : [0, 1, 2, 3];
    for (final i in order) {
      if (keys[i] != null) return keyName(keys[i], pad: i >= keySlots);
    }
    return '-';
  }

  /// Binds a key to a slot. A key bound elsewhere moves here.
  void bind(InputAction a, int slot, LogicalKeyboardKey k) {
    if (!fits(slot, k)) return;
    for (final list in _map.values) {
      for (var i = 0; i < list.length; i++) {
        if (list[i] == k) list[i] = null;
      }
    }
    _map[a]![slot] = k;
    _changed();
  }

  void clear(InputAction a, int slot) {
    _map[a]![slot] = null;
    _changed();
  }

  void resetDefaults({bool save = true}) {
    for (final a in InputAction.values) {
      _map[a] = List.of(_defaults[a]!);
    }
    if (save) _changed();
  }

  void _changed() {
    version.value++;
    _save();
  }

  static String _prefKey(InputAction a, int slot) => 'runny_bind_${a.name}_$slot';

  Future<void> load() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      for (final a in InputAction.values) {
        for (var i = 0; i < slots; i++) {
          final id = prefs.getInt(_prefKey(a, i));
          if (id == null) continue; // not saved yet: keep the default
          final k = id == 0 ? null : LogicalKeyboardKey.findKeyByKeyId(id);
          _map[a]![i] = k != null && fits(i, k) ? k : null;
        }
      }
      version.value++;
    } catch (_) {}
  }

  Future<void> _save() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      for (final a in InputAction.values) {
        for (var i = 0; i < slots; i++) {
          await prefs.setInt(_prefKey(a, i), _map[a]![i]?.keyId ?? 0);
        }
      }
    } catch (_) {}
  }
}

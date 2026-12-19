import 'dart:async';

import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';
import 'package:url_launcher/url_launcher.dart';

import '../game/daily_system.dart';
import '../game/input_bindings.dart';
import '../game/pixel_art.dart';
import '../game/runny_game.dart';

Future<void> _openUrl(String url) async {
  final uri = Uri.parse(url);
  await launchUrl(uri, mode: LaunchMode.externalApplication);
}

TextStyle _pixelStyle({
  double size = 16,
  Color color = Colors.white,
  Color shadow = GamePalette.black,
  double shadowOffset = 2,
}) {
  return TextStyle(
    fontFamily: 'monospace',
    fontSize: size,
    fontWeight: FontWeight.w900,
    letterSpacing: 1.5,
    color: color,
    height: 1.1,
    shadows: [
      Shadow(
        offset: Offset(shadowOffset, shadowOffset),
        color: shadow,
      ),
    ],
  );
}

class StartOverlay extends StatefulWidget {
  final RunnyGame game;

  const StartOverlay({super.key, required this.game});

  @override
  State<StartOverlay> createState() => _StartOverlayState();
}

class _StartOverlayState extends State<StartOverlay> {
  String? _activePanel;
  bool _blinkVisible = true;
  late final Timer _timer;

  void _togglePanel(String id) {
    setState(() => _activePanel = _activePanel == id ? null : id);
    widget.game.menuPanelOpen = _activePanel != null;
  }

  void _closePanel() => setState(() {
    _activePanel = _activePanel == 'controls' ? 'options' : null;
    widget.game.menuPanelOpen = _activePanel != null;
  });

  @override
  void initState() {
    super.initState();
    _timer = Timer.periodic(const Duration(milliseconds: 500), (_) {
      if (mounted) {
        setState(() => _blinkVisible = !_blinkVisible);
      }
    });
  }

  @override
  void dispose() {
    _timer.cancel();
    widget.game.menuPanelOpen = false;
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return _BackKeys(
      onBack: _activePanel == null ? null : _closePanel,
      child: _buildMenu(context),
    );
  }

  Widget _buildMenu(BuildContext context) {
    return SafeArea(
      child: Stack(
        children: [
          Positioned(
            top: 10,
            left: 14,
            right: 14,
            child: Row(
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: [
                ValueListenableBuilder<int>(
                  valueListenable: widget.game.daily.bankedCoins,
                  builder: (_, bank, _) => _Badge(
                    label: '$bank',
                    color: GamePalette.goldBright,
                    icon: const _MiniPixelIcon(
                      rows: _miniCoinRows,
                      palette: {
                        'K': GamePalette.black,
                        'Y': GamePalette.goldBright,
                        'G': GamePalette.goldMid,
                        'W': GamePalette.white,
                      },
                    ),
                  ),
                ),
                Flexible(
                  child: Wrap(
                    alignment: WrapAlignment.end,
                    spacing: 6,
                    runSpacing: 6,
                    children: [
                      _Btn(
                        onTap: () => _openUrl('https://github.com/acidstout/Runny'),
                        child: const _Badge(
                          label: 'GITHUB',
                          color: GamePalette.white,
                        ),
                      ),
                      _Btn(
                        onTap: () => _togglePanel(
                          _activePanel == 'controls' ? 'controls' : 'options',
                        ),
                        child: _Badge(
                          label: _activePanel == 'options' || _activePanel == 'controls'
                              ? 'CLOSE'
                              : 'OPTIONS',
                          color: GamePalette.accentCyan,
                        ),
                      ),
                      _Btn(
                        onTap: () => _togglePanel('missions'),
                        child: _Badge(
                          label: _activePanel == 'missions' ? 'CLOSE' : 'MISSIONS',
                          color: GamePalette.grassBright,
                        ),
                      ),
                      _Btn(
                        onTap: () => _togglePanel('upgrades'),
                        child: _Badge(
                          label: _activePanel == 'upgrades' ? 'CLOSE' : 'UPGRADES',
                          color: GamePalette.accentCyan,
                        ),
                      ),
                      _Btn(
                        onTap: () => _togglePanel('stats'),
                        child: _Badge(
                          label: _activePanel == 'stats' ? 'CLOSE' : 'STATS',
                          color: GamePalette.steel,
                        ),
                      ),
                      _Btn(
                        onTap: () => _togglePanel('shop'),
                        child: _Badge(
                          label: _activePanel == 'shop' ? 'CLOSE' : 'SHOP',
                          color: GamePalette.goldBright,
                        ),
                      ),
                    ],
                  ),
                ),
              ],
            ),
          ),
          Center(
            child: Padding(
              padding: const EdgeInsets.symmetric(horizontal: 20),
              child: FittedBox(
                fit: BoxFit.scaleDown,
                child: switch (_activePanel) {
                  'options' => Container(
                    width: 330,
                    padding: const EdgeInsets.all(16),
                    decoration: BoxDecoration(
                      color: GamePalette.panelBg,
                      border: Border.all(color: GamePalette.white, width: 3),
                    ),
                    child: Column(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        Row(
                          mainAxisAlignment: MainAxisAlignment.spaceBetween,
                          children: [
                            Text('OPTIONS', style: _pixelStyle(size: 15)),
                            _Btn(
                              autofocus: true,
                              onTap: _closePanel,
                              child: const _Badge(label: 'DONE', color: GamePalette.goldBright),
                            ),
                          ],
                        ),
                        const SizedBox(height: 8),
                        _SoundControls(game: widget.game),
                        const SizedBox(height: 8),
                        _Btn(
                          onTap: () => setState(() => _activePanel = 'controls'),
                          child: const _Badge(
                            label: 'CONTROLS: KEYS & GAMEPAD',
                            color: GamePalette.accentCyan,
                          ),
                        ),
                      ],
                    ),
                  ),
                  'controls' => _ControlsPanel(
                      input: widget.game.input,
                      onClose: _closePanel,
                    ),
                  'missions' => _MissionsPanel(
                      daily: widget.game.daily,
                      onClose: _closePanel,
                    ),
                  'upgrades' => _UpgradesPanel(
                      daily: widget.game.daily,
                      princess: widget.game.princessMode.value,
                      onClose: _closePanel,
                    ),
                  'stats' => _StatsPanel(
                      daily: widget.game.daily,
                      bestScore: widget.game.bestScoreNotifier.value,
                      onClose: _closePanel,
                    ),
                  'shop' => _ShopPanel(
                      game: widget.game,
                      onClose: _closePanel,
                    ),
                  _ => _buildMainMenu(),
                },
              ),
            ),
          ),
        ],
      ),
    );
  }

  Widget _buildMainMenu() {
    return Column(
      mainAxisSize: MainAxisSize.min,
      children: [
        Container(
          padding: const EdgeInsets.symmetric(horizontal: 28, vertical: 12),
          decoration: BoxDecoration(
            color: GamePalette.panelBg,
            border: Border.all(color: GamePalette.white, width: 4),
            boxShadow: const [
              BoxShadow(color: GamePalette.black, offset: Offset(6, 6)),
            ],
          ),
          child: Column(
            children: [
              Text(
                'RUNNY',
                style: _pixelStyle(
                  size: 34,
                  color: GamePalette.goldBright,
                  shadow: GamePalette.accentRed,
                  shadowOffset: 4,
                ),
              ),
              const SizedBox(height: 4),
              _InputHint(input: widget.game.input),
            ],
          ),
        ),
        const SizedBox(height: 22),
        _Btn(
          autofocus: true,
          onTap: widget.game.startGame,
          child: Container(
            padding: const EdgeInsets.symmetric(horizontal: 24, vertical: 11),
            decoration: BoxDecoration(
              color: GamePalette.grassMid,
              border: Border.all(color: GamePalette.white, width: 3),
              boxShadow: const [
                BoxShadow(color: GamePalette.black, offset: Offset(4, 4)),
              ],
            ),
            child: AnimatedOpacity(
              opacity: _blinkVisible ? 1 : 0.65,
              duration: Duration.zero,
              child: _PlayPrompt(input: widget.game.input),
            ),
          ),
        ),
      ],
    );
  }
}

/// Music and sound effects, each with an on/off badge and a volume slider.
class _SoundControls extends StatelessWidget {
  final RunnyGame game;
  const _SoundControls({required this.game});

  @override
  Widget build(BuildContext context) => Column(
    mainAxisSize: MainAxisSize.min,
    children: [
      _VolumeRow(
        name: 'MUSIC',
        enabled: game.music.enabled,
        volume: game.music.volume,
        onToggle: game.toggleMusic,
        onChanged: game.setMusicVolume,
        onChangeEnd: game.saveMusicVolume,
      ),
      _VolumeRow(
        name: 'SFX',
        enabled: game.sfxEnabledNotifier,
        volume: game.sfxVolume,
        onToggle: game.toggleSfx,
        onChanged: (v) => game.sfxVolume.value = v,
        onChangeEnd: game.saveSfxVolume,
      ),
    ],
  );
}

class _VolumeRow extends StatelessWidget {
  final String name;
  final ValueNotifier<bool> enabled;
  final ValueNotifier<double> volume;
  final VoidCallback onToggle;
  final ValueChanged<double> onChanged;
  final ValueChanged<double> onChangeEnd;

  const _VolumeRow({
    required this.name,
    required this.enabled,
    required this.volume,
    required this.onToggle,
    required this.onChanged,
    required this.onChangeEnd,
  });

  @override
  Widget build(BuildContext context) => ValueListenableBuilder<bool>(
    valueListenable: enabled,
    builder: (_, on, _) => ValueListenableBuilder<double>(
      valueListenable: volume,
      builder: (_, v, _) => Row(
        children: [
          SizedBox(
            width: 104,
            child: _Btn(
              onTap: onToggle,
              child: _Badge(
                label: on ? '$name ON' : '$name OFF',
                color: on ? GamePalette.accentCyan : GamePalette.steel,
              ),
            ),
          ),
          Expanded(
            child: Slider(
              value: v,
              divisions: 20,
              activeColor: GamePalette.accentCyan,
              inactiveColor: GamePalette.steel,
              onChanged: on ? onChanged : null,
              onChangeEnd: onChangeEnd,
            ),
          ),
          SizedBox(
            width: 40,
            child: Text(
              '${(v * 100).round()}%',
              textAlign: TextAlign.right,
              style: _pixelStyle(size: 11),
            ),
          ),
        ],
      ),
    ),
  );
}

/// A tappable widget that a keyboard or gamepad can also focus and press (Enter,
/// Space or A). The focused one gets a gold frame once keys are in use.
class _Btn extends StatefulWidget {
  final VoidCallback? onTap;
  final Widget child;
  final bool autofocus;
  final FocusNode? focusNode;

  const _Btn({
    required this.onTap,
    required this.child,
    this.autofocus = false,
    this.focusNode,
  });

  @override
  State<_Btn> createState() => _BtnState();
}

class _BtnState extends State<_Btn> {
  bool _highlight = false;
  FocusNode? _own;
  FocusNode get _node => widget.focusNode ?? (_own ??= FocusNode());

  @override
  void initState() {
    super.initState();
    // Take the focus outright: plain autofocus yields to the game's focus node,
    // which still holds it when a menu opens over a run.
    if (widget.autofocus) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) _node.requestFocus();
      });
    }
  }

  @override
  void dispose() {
    _own?.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => FocusableActionDetector(
    focusNode: _node,
    actions: {
      ActivateIntent: CallbackAction<ActivateIntent>(
        onInvoke: (_) {
          widget.onTap?.call();
          return null;
        },
      ),
    },
    onShowFocusHighlight: (v) => setState(() => _highlight = v),
    child: GestureDetector(
      onTap: widget.onTap,
      child: DecoratedBox(
        position: DecorationPosition.foreground,
        decoration: BoxDecoration(
          border: _highlight
              ? Border.all(color: GamePalette.goldBright, width: 3)
              : null,
        ),
        child: widget.child,
      ),
    ),
  );
}

/// Escape, B and the gamepad's Back go back one menu level.
class _BackKeys extends StatelessWidget {
  final VoidCallback? onBack;
  final Widget child;
  const _BackKeys({required this.onBack, required this.child});

  @override
  Widget build(BuildContext context) {
    // Always the same widget, so opening a panel keeps the subtree (and focus).
    final back = onBack;
    return CallbackShortcuts(
      bindings: {
        if (back != null)
          for (final k in [
            LogicalKeyboardKey.escape,
            LogicalKeyboardKey.gameButtonB,
            LogicalKeyboardKey.gameButtonSelect,
          ])
            SingleActivator(k): back,
      },
      child: child,
    );
  }
}

class _PlayPrompt extends StatelessWidget {
  final InputBindings input;
  const _PlayPrompt({required this.input});

  @override
  Widget build(BuildContext context) => ListenableBuilder(
    listenable: Listenable.merge([input.padUsedLast, input.version]),
    builder: (_, _) {
      final jump = input.promptFor(InputAction.jump);
      final text = input.padUsedLast.value == null
          ? 'TAP TO PLAY'
          : 'PRESS ${jump == '-' ? 'ENTER' : jump} TO PLAY';
      return Text(text, style: _pixelStyle(size: 16, color: GamePalette.white));
    },
  );
}

class _InputHint extends StatelessWidget {
  final InputBindings input;
  const _InputHint({required this.input});

  @override
  Widget build(BuildContext context) => ListenableBuilder(
    listenable: Listenable.merge([input.padUsedLast, input.version]),
    builder: (_, _) {
      final text = input.padUsedLast.value == null
          ? 'TAP TO JUMP (X3)  •  SWIPE DOWN TO SLAM'
          : '${input.promptFor(InputAction.jump)} JUMP (X3)  •  '
                '${input.promptFor(InputAction.slam)} SLAM  •  '
                '${input.promptFor(InputAction.pause)} PAUSE';
      return Text(text, style: _pixelStyle(size: 12, color: GamePalette.accentCyan));
    },
  );
}

/// The rebind dialog: two keyboard and two gamepad slots per action.
class _ControlsPanel extends StatefulWidget {
  final InputBindings input;
  final VoidCallback onClose;
  const _ControlsPanel({required this.input, required this.onClose});

  @override
  State<_ControlsPanel> createState() => _ControlsPanelState();
}

class _ControlsPanelState extends State<_ControlsPanel> {
  final _capture = FocusNode(debugLabel: 'capture');
  late final _slotNodes = [
    for (var i = 0; i < InputAction.values.length * InputBindings.slots; i++)
      FocusNode(debugLabel: 'slot $i'),
  ];
  InputAction? _action;
  int _slot = 0;

  @override
  void dispose() {
    _capture.dispose();
    for (final n in _slotNodes) {
      n.dispose();
    }
    super.dispose();
  }

  FocusNode _node(InputAction a, int slot) =>
      _slotNodes[a.index * InputBindings.slots + slot];

  void _start(InputAction a, int slot) {
    if (_action == a && _slot == slot) return _end();
    setState(() {
      _action = a;
      _slot = slot;
    });
    _capture.requestFocus();
  }

  void _end() {
    final a = _action;
    setState(() => _action = null);
    if (a != null) _node(a, _slot).requestFocus();
  }

  KeyEventResult _onKey(FocusNode _, KeyEvent event) {
    final a = _action;
    if (a == null) return KeyEventResult.ignored;
    if (event is! KeyDownEvent) return KeyEventResult.handled;
    final k = event.logicalKey;
    if (k == LogicalKeyboardKey.delete || k == LogicalKeyboardKey.backspace) {
      widget.input.clear(a, _slot);
    } else if (InputBindings.fits(_slot, k)) {
      widget.input.bind(a, _slot, k);
    }
    // Escape, fixed keys and keys of the other device cancel.
    _end();
    return KeyEventResult.handled;
  }

  @override
  Widget build(BuildContext context) {
    final input = widget.input;
    final capturing = _action != null;
    final String line1, line2;
    if (capturing && _slot < InputBindings.keySlots) {
      line1 = 'PRESS THE NEW KEY';
      line2 = 'DEL CLEARS THE SLOT  •  ESC CANCELS';
    } else if (capturing) {
      line1 = 'PRESS A GAMEPAD BUTTON';
      line2 = 'DEL CLEARS THE SLOT  •  ESC CANCELS';
    } else {
      line1 = 'PICK A SLOT, THEN PRESS A KEY OR BUTTON';
      line2 = 'ESC, ENTER AND BACK ARE FIXED';
    }
    Widget head(String t) => SizedBox(
      width: 74,
      child: Text(t, textAlign: TextAlign.center, style: _pixelStyle(size: 10, color: GamePalette.steel)),
    );
    return Focus(
      focusNode: _capture,
      onKeyEvent: _onKey,
      child: Container(
        width: 460,
        padding: const EdgeInsets.all(14),
        decoration: BoxDecoration(
          color: GamePalette.panelBg,
          border: Border.all(color: GamePalette.white, width: 3),
          boxShadow: const [BoxShadow(color: GamePalette.black, offset: Offset(5, 5))],
        ),
        child: ValueListenableBuilder<int>(
          valueListenable: input.version,
          builder: (_, _, _) => Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              Text('CONTROLS', style: _pixelStyle(size: 16, color: GamePalette.goldBright)),
              const SizedBox(height: 8),
              Row(
                children: [
                  const SizedBox(width: 70),
                  head('KEY 1'),
                  head('KEY 2'),
                  head('PAD 1'),
                  head('PAD 2'),
                ],
              ),
              const SizedBox(height: 4),
              for (final a in InputAction.values)
                Padding(
                  padding: const EdgeInsets.only(bottom: 4),
                  child: Row(
                    children: [
                      SizedBox(width: 70, child: Text(a.label, style: _pixelStyle(size: 12))),
                      for (var i = 0; i < InputBindings.slots; i++)
                        SizedBox(
                          width: 74,
                          child: Padding(
                            padding: const EdgeInsets.symmetric(horizontal: 3),
                            child: _Btn(
                              autofocus: a == InputAction.jump && i == 0,
                              focusNode: _node(a, i),
                              onTap: () => _start(a, i),
                              child: Container(
                                alignment: Alignment.center,
                                padding: const EdgeInsets.symmetric(vertical: 5),
                                decoration: BoxDecoration(
                                  color: _action == a && _slot == i
                                      ? GamePalette.accentRed
                                      : GamePalette.black.withValues(alpha: 0.45),
                                  border: Border.all(
                                    color: i < InputBindings.keySlots
                                        ? GamePalette.white
                                        : GamePalette.accentCyan,
                                    width: 2,
                                  ),
                                ),
                                child: Text(
                                  _action == a && _slot == i
                                      ? '...'
                                      : InputBindings.keyName(
                                          input.key(a, i),
                                          pad: i >= InputBindings.keySlots,
                                        ),
                                  style: _pixelStyle(size: 10),
                                ),
                              ),
                            ),
                          ),
                        ),
                    ],
                  ),
                ),
              const SizedBox(height: 6),
              Text(line1, style: _pixelStyle(size: 10, color: GamePalette.accentCyan)),
              Text(line2, style: _pixelStyle(size: 9, color: GamePalette.steel)),
              const SizedBox(height: 10),
              Row(
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  _Btn(
                    onTap: () {
                      setState(() => _action = null);
                      input.resetDefaults();
                    },
                    child: const _Badge(label: 'DEFAULTS', color: GamePalette.goldBright),
                  ),
                  const SizedBox(width: 10),
                  _Btn(
                    onTap: widget.onClose,
                    child: const _Badge(label: 'BACK', color: GamePalette.grassBright),
                  ),
                ],
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _Badge extends StatelessWidget {
  final String label;
  final Color color;
  final Widget? icon;

  const _Badge({required this.label, required this.color, this.icon});

  @override
  Widget build(BuildContext context) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
      decoration: BoxDecoration(
        color: GamePalette.panelBg,
        border: Border.all(color: color, width: 2),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          if (icon != null) ...[
            icon!,
            const SizedBox(width: 5),
          ],
          Flexible(
            child: Text(
              label,
              softWrap: false,
              overflow: TextOverflow.fade,
              style: _pixelStyle(size: 11, color: color),
            ),
          ),
        ],
      ),
    );
  }
}

const _miniCoinRows = [
  '.KKKK.',
  'KYYYYK',
  'KYWWGK',
  'KYWGKK',
  'KYGGGK',
  '.KKKK.',
];

class _MiniPixelIcon extends StatelessWidget {
  final List<String> rows;
  final Map<String, Color> palette;

  const _MiniPixelIcon({required this.rows, required this.palette});

  @override
  Widget build(BuildContext context) {
    final w = rows.isEmpty ? 6.0 : rows[0].length * 2.0;
    final h = rows.length * 2.0;
    return CustomPaint(
      size: Size(w, h),
      painter: _PixelGridPainter(rows, palette, 2.0),
    );
  }
}

class _PixelGridPainter extends CustomPainter {
  final List<String> rows;
  final Map<String, Color> palette;
  final double pixelSize;

  _PixelGridPainter(this.rows, this.palette, this.pixelSize);

  @override
  void paint(Canvas canvas, Size size) {
    final paint = Paint()..isAntiAlias = false;
    for (var y = 0; y < rows.length; y++) {
      final row = rows[y];
      for (var x = 0; x < row.length; x++) {
        final color = palette[row[x]];
        if (color != null) {
          paint.color = color;
          canvas.drawRect(
            Rect.fromLTWH(x * pixelSize, y * pixelSize, pixelSize, pixelSize),
            paint,
          );
        }
      }
    }
  }

  @override
  bool shouldRepaint(_PixelGridPainter oldDelegate) => false;
}

class _HeroPreview extends StatelessWidget {
  final HeroSkin skin;
  final double pixelSize;

  const _HeroPreview({required this.skin, this.pixelSize = 1.0});

  @override
  Widget build(BuildContext context) {
    return CustomPaint(
      size: Size(skin.rows.first.length * pixelSize, skin.rows.length * pixelSize),
      painter: _HeroPreviewPainter(skin, pixelSize),
    );
  }
}

class _HeroPreviewPainter extends CustomPainter {
  final Map<String, Color> palette;
  final double pixelSize;

  final HeroSkin skin;
  _HeroPreviewPainter(this.skin, this.pixelSize) : palette = skin.toPalette();

  @override
  void paint(Canvas canvas, Size size) {
    final paint = Paint()..isAntiAlias = false;
    for (var y = 0; y < skin.rows.length; y++) {
      final row = skin.rows[y];
      for (var x = 0; x < row.length; x++) {
        final color = palette[row[x]];
        if (color != null) {
          paint.color = color;
          canvas.drawRect(
            Rect.fromLTWH(x * pixelSize, y * pixelSize, pixelSize, pixelSize),
            paint,
          );
        }
      }
    }
    if (skin.sparkles) drawStarlight(canvas, 0, 0, size.width, 0);
  }

  @override
  bool shouldRepaint(_HeroPreviewPainter oldDelegate) => oldDelegate.palette != palette;
}

class _ShopPanel extends StatelessWidget {
  final RunnyGame game;
  final VoidCallback onClose;

  const _ShopPanel({required this.game, required this.onClose});

  @override
  Widget build(BuildContext context) {
    return Container(
      width: 460,
      padding: const EdgeInsets.all(14),
      decoration: BoxDecoration(
        color: GamePalette.panelBg,
        border: Border.all(color: GamePalette.white, width: 3),
        boxShadow: const [
          BoxShadow(color: GamePalette.black, offset: Offset(5, 5)),
        ],
      ),
      child: ValueListenableBuilder<bool>(
        valueListenable: game.princessMode,
        builder: (_, _, _) => ValueListenableBuilder<int>(
        valueListenable: game.skinIndexNotifier,
        builder: (_, selectedIdx, _) => ValueListenableBuilder<int>(
          valueListenable: game.daily.bankedCoins,
          builder: (_, bank, _) => Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              Row(
                mainAxisAlignment: MainAxisAlignment.spaceBetween,
                children: [
                  Text(
                    game.princessMode.value ? 'ROYAL WARDROBE' : 'SKIN SHOP',
                    style: _pixelStyle(size: 16, color: GamePalette.goldBright),
                  ),
                  Text(
                    'COINS: $bank',
                    style: _pixelStyle(size: 13, color: GamePalette.accentCyan),
                  ),
                ],
              ),
              const SizedBox(height: 10),
              Wrap(
                spacing: 8,
                runSpacing: 8,
                children: [
                  for (var i = 0; i < heroSkins.length; i++)
                    _ShopCard(
                      skin: game.skinAt(i),
                      unlocked: game.daily.isSkinUnlocked(heroSkins[i].id),
                      equipped: selectedIdx == i,
                      canAfford: bank >= heroSkins[i].cost,
                      onTap: () async {
                        if (game.daily.isSkinUnlocked(heroSkins[i].id)) {
                          await game.selectSkin(i);
                        } else {
                          await game.unlockSkinAt(i);
                        }
                      },
                    ),
                ],
              ),
              const SizedBox(height: 12),
              Wrap(
                alignment: WrapAlignment.center,
                runSpacing: 8,
                children: [
                  _Btn(
                    onTap: () => game.togglePrincessMode(),
                    child: Container(
                      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 7),
                      decoration: BoxDecoration(
                        color: game.princessMode.value
                            ? GamePalette.accentRed
                            : GamePalette.panelBg,
                        border: Border.all(
                          color: game.princessOwned || bank >= princessCost
                              ? GamePalette.goldBright
                              : GamePalette.steelDark,
                          width: 2,
                        ),
                      ),
                      child: Text(
                        game.princessOwned
                            ? 'MODE: ${game.princessMode.value ? 'PRINCESS' : 'CLASSIC'}'
                            : 'PRINCESS: $princessCost C',
                        style: _pixelStyle(size: 12, color: GamePalette.white),
                      ),
                    ),
                  ),
                  const SizedBox(width: 10),
                  ValueListenableBuilder<bool>(
                    valueListenable: game.winterThemeNotifier,
                    builder: (_, winterOn, _) => _Btn(
                      onTap: () => game.toggleWinterTheme(),
                      child: Container(
                        padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 7),
                        decoration: BoxDecoration(
                          color: winterOn ? GamePalette.skyDeep : GamePalette.panelBg,
                          border: Border.all(
                            color: winterOn ? GamePalette.accentCyan : GamePalette.white,
                            width: 2,
                          ),
                        ),
                        child: Text(
                          winterOn ? 'WINTER THEME: ON' : 'WINTER THEME: OFF',
                          style: _pixelStyle(
                            size: 12,
                            color: winterOn ? GamePalette.white : GamePalette.steel,
                          ),
                        ),
                      ),
                    ),
                  ),
                  const SizedBox(width: 10),
                  _Btn(
                    autofocus: true,
                    onTap: onClose,
                    child: Container(
                      padding: const EdgeInsets.symmetric(horizontal: 18, vertical: 7),
                      decoration: BoxDecoration(
                        color: GamePalette.grassMid,
                        border: Border.all(color: GamePalette.white, width: 2),
                      ),
                      child: Text('BACK', style: _pixelStyle(size: 13)),
                    ),
                  ),
                ],
              ),
            ],
          ),
        ),
        ),
      ),
    );
  }
}

class _ShopCard extends StatelessWidget {
  final HeroSkin skin;
  final bool unlocked;
  final bool equipped;
  final bool canAfford;
  final VoidCallback onTap;

  const _ShopCard({
    required this.skin,
    required this.unlocked,
    required this.equipped,
    required this.canAfford,
    required this.onTap,
  });

  @override
  Widget build(BuildContext context) {
    final borderColor = equipped
        ? GamePalette.grassBright
        : unlocked
            ? GamePalette.white
            : GamePalette.steelDark;
    final actionText = equipped
        ? 'EQUIPPED'
        : unlocked
            ? 'EQUIP'
            : '${skin.cost} C';
    final actionColor = equipped
        ? GamePalette.grassBright
        : unlocked
            ? GamePalette.accentCyan
            : canAfford
                ? GamePalette.goldBright
                : GamePalette.steelDark;

    return _Btn(
      onTap: onTap,
      child: Container(
        width: 100,
        padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 8),
        decoration: BoxDecoration(
          color: GamePalette.black.withValues(alpha: 0.45),
          border: Border.all(color: borderColor, width: 2),
        ),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            _HeroPreview(skin: skin, pixelSize: skin.classic ? 2 : 1),
            const SizedBox(height: 6),
            Text(
              skin.name,
              style: _pixelStyle(size: 10, color: GamePalette.white),
            ),
            const SizedBox(height: 3),
            Text(
              actionText,
              style: _pixelStyle(size: 10, color: actionColor),
            ),
          ],
        ),
      ),
    );
  }
}

class _UpgradesPanel extends StatelessWidget {
  final DailySystem daily;
  final bool princess;
  final VoidCallback onClose;

  const _UpgradesPanel({
    required this.daily,
    required this.princess,
    required this.onClose,
  });

  @override
  Widget build(BuildContext context) {
    return Container(
      width: 360,
      padding: const EdgeInsets.all(16),
      decoration: BoxDecoration(
        color: GamePalette.panelBg,
        border: Border.all(color: GamePalette.white, width: 3),
        boxShadow: const [
          BoxShadow(color: GamePalette.black, offset: Offset(5, 5)),
        ],
      ),
      child: ValueListenableBuilder<int>(
        valueListenable: daily.missionVersion,
        builder: (_, _, _) => ValueListenableBuilder<int>(
          valueListenable: daily.bankedCoins,
          builder: (_, bank, _) => Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              Text(
                'UPGRADES   •   $bank COINS',
                style: _pixelStyle(size: 18, color: GamePalette.accentCyan),
              ),
              const SizedBox(height: 12),
              for (final spec in upgradeSpecs) ...[
                _UpgradeRow(
                  spec: spec,
                  princess: princess,
                  level: daily.upgradeLevel(spec.id),
                  bank: bank,
                  onBuy: () => daily.buyUpgrade(spec.id),
                ),
                const SizedBox(height: 8),
              ],
              const SizedBox(height: 6),
              _Btn(
                autofocus: true,
                onTap: onClose,
                child: Container(
                  padding: const EdgeInsets.symmetric(horizontal: 18, vertical: 8),
                  decoration: BoxDecoration(
                    color: GamePalette.grassMid,
                    border: Border.all(color: GamePalette.white, width: 2),
                  ),
                  child: Text('BACK', style: _pixelStyle(size: 13)),
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _UpgradeRow extends StatelessWidget {
  final UpgradeSpec spec;
  final bool princess;
  final int level;
  final int bank;
  final VoidCallback onBuy;

  const _UpgradeRow({
    required this.spec,
    required this.princess,
    required this.level,
    required this.bank,
    required this.onBuy,
  });

  @override
  Widget build(BuildContext context) {
    final isMax = level >= spec.maxLevel;
    final cost = isMax ? 0 : spec.costs[level];
    final canBuy = !isMax && bank >= cost;
    return Row(
      children: [
        Expanded(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(spec.id == 'court' ? courtNames[level] : spec.name, style: _pixelStyle(size: 11, color: GamePalette.white)),
              const SizedBox(height: 2),
              Text(spec.id == 'court' ? (princess ? courtHints[level] : 'PRINCESS MODE ONLY') : spec.desc, style: _pixelStyle(size: 9, color: GamePalette.steel)),
              const SizedBox(height: 3),
              Row(
                children: [
                  for (var i = 0; i < spec.maxLevel; i++)
                    Container(
                      width: 14,
                      height: 6,
                      margin: const EdgeInsets.only(right: 4),
                      color: i < level ? GamePalette.accentCyan : GamePalette.steelDark,
                    ),
                ],
              ),
            ],
          ),
        ),
        _Btn(
          onTap: canBuy ? onBuy : null,
          child: Container(
            padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 6),
            decoration: BoxDecoration(
              color: isMax
                  ? GamePalette.grassMid
                  : canBuy
                      ? GamePalette.goldBright
                      : GamePalette.steelDark,
              border: Border.all(color: GamePalette.white, width: 2),
            ),
            child: Text(
              isMax ? 'MAX' : '$cost',
              style: _pixelStyle(
                size: 11,
                color: (isMax || !canBuy) ? GamePalette.white : GamePalette.black,
                shadowOffset: (isMax || !canBuy) ? 2 : 0,
              ),
            ),
          ),
        ),
      ],
    );
  }
}

class _StatsPanel extends StatelessWidget {
  final DailySystem daily;
  final int bestScore;
  final VoidCallback onClose;

  const _StatsPanel({
    required this.daily,
    required this.bestScore,
    required this.onClose,
  });

  @override
  Widget build(BuildContext context) {
    return Container(
      width: 360,
      padding: const EdgeInsets.all(16),
      decoration: BoxDecoration(
        color: GamePalette.panelBg,
        border: Border.all(color: GamePalette.white, width: 3),
        boxShadow: const [
          BoxShadow(color: GamePalette.black, offset: Offset(5, 5)),
        ],
      ),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        children: [
          Text(
            'LIFETIME STATS',
            style: _pixelStyle(size: 18, color: GamePalette.goldBright),
          ),
          const SizedBox(height: 10),
          _StatRow(label: 'BEST SCORE', value: '$bestScore', color: GamePalette.accentCyan),
          const SizedBox(height: 4),
          _StatRow(label: 'TOTAL RUNS', value: '${daily.totalRuns}', color: GamePalette.white),
          const SizedBox(height: 4),
          _StatRow(label: 'TOTAL STOMPS', value: '${daily.totalStomps}', color: GamePalette.grassBright),
          const SizedBox(height: 4),
          _StatRow(label: 'TOTAL COINS', value: '${daily.totalCoins}', color: GamePalette.goldBright),
          const SizedBox(height: 4),
          _StatRow(label: 'BEST COMBO', value: 'x${daily.bestCombo}', color: GamePalette.accentRed),
          const SizedBox(height: 10),
          Wrap(
            spacing: 6,
            runSpacing: 6,
            alignment: WrapAlignment.center,
            children: [
              for (final m in milestoneSpecs)
                _Badge(
                  label: m.label,
                  color: m.check(daily) ? GamePalette.goldBright : GamePalette.steelDark,
                ),
            ],
          ),
          const SizedBox(height: 12),
          _Btn(
            autofocus: true,
            onTap: onClose,
            child: Container(
              padding: const EdgeInsets.symmetric(horizontal: 18, vertical: 8),
              decoration: BoxDecoration(
                color: GamePalette.grassMid,
                border: Border.all(color: GamePalette.white, width: 2),
              ),
              child: Text('BACK', style: _pixelStyle(size: 13)),
            ),
          ),
        ],
      ),
    );
  }
}

class _MissionsPanel extends StatelessWidget {
  final DailySystem daily;
  final VoidCallback onClose;

  const _MissionsPanel({required this.daily, required this.onClose});

  @override
  Widget build(BuildContext context) {
    return Container(
      width: 340,
      padding: const EdgeInsets.all(16),
      decoration: BoxDecoration(
        color: GamePalette.panelBg,
        border: Border.all(color: GamePalette.white, width: 3),
        boxShadow: const [
          BoxShadow(color: GamePalette.black, offset: Offset(5, 5)),
        ],
      ),
      child: ValueListenableBuilder<int>(
        valueListenable: daily.missionVersion,
        builder: (_, _, _) => Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            Text(
              'DAILY MISSIONS',
              style: _pixelStyle(size: 18, color: GamePalette.goldBright),
            ),
            const SizedBox(height: 12),
            for (final m in daily.missions) ...[
              _MissionRow(mission: m),
              const SizedBox(height: 8),
            ],
            const SizedBox(height: 8),
            _Btn(
              autofocus: true,
              onTap: onClose,
              child: Container(
                padding: const EdgeInsets.symmetric(horizontal: 18, vertical: 8),
                decoration: BoxDecoration(
                  color: GamePalette.grassMid,
                  border: Border.all(color: GamePalette.white, width: 2),
                ),
                child: Text('BACK', style: _pixelStyle(size: 13)),
              ),
            ),
          ],
        ),
      ),
    );
  }
}

class _MissionRow extends StatelessWidget {
  final DailyMission mission;

  const _MissionRow({required this.mission});

  @override
  Widget build(BuildContext context) {
    final done = mission.isCompleted;
    return Row(
      mainAxisAlignment: MainAxisAlignment.spaceBetween,
      children: [
        Expanded(
          child: Text(
            mission.label,
            style: _pixelStyle(
              size: 11,
              color: done ? GamePalette.grassBright : GamePalette.white,
            ),
          ),
        ),
        Text(
          done ? 'DONE +${mission.reward}' : '${mission.progress}/${mission.target}',
          style: _pixelStyle(
            size: 11,
            color: done ? GamePalette.goldBright : GamePalette.accentCyan,
          ),
        ),
      ],
    );
  }
}

/// Touch controls: tap to jump (three times in the air), swipe down to slam.
class _TouchControl extends StatelessWidget {
  final RunnyGame game;
  const _TouchControl({required this.game});

  @override
  Widget build(BuildContext context) => Listener(
    behavior: HitTestBehavior.opaque,
    onPointerDown: (_) {
      if (game.state == GameState.playing) game.player.requestJump();
    },
    onPointerMove: (event) {
      if (game.state == GameState.playing && event.delta.dy > 5) {
        game.player.fastFall();
      }
    },
  );
}

class HudOverlay extends StatelessWidget {
  final RunnyGame game;

  const HudOverlay({super.key, required this.game});

  @override
  Widget build(BuildContext context) {
    return Stack(
      fit: StackFit.expand,
      children: [
        _TouchControl(game: game),
        IgnorePointer(child: _indicators()),
        SafeArea(
          child: Align(
            alignment: Alignment.topRight,
            child: GestureDetector(
              behavior: HitTestBehavior.opaque,
              onTap: game.pauseGame,
              child: const Padding(
                padding: EdgeInsets.symmetric(horizontal: 16, vertical: 12),
                child: _Badge(label: 'II', color: GamePalette.white),
              ),
            ),
          ),
        ),
      ],
    );
  }

  Widget _indicators() {
    return SafeArea(
      child: Stack(
        children: [
          Padding(
            padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: [
                Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Row(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        ValueListenableBuilder<int>(
                          valueListenable: game.scoreNotifier,
                          builder: (_, score, _) => Text(
                            'SCORE ${score.toString().padLeft(5, '0')}',
                            style: _pixelStyle(size: 18, color: GamePalette.white),
                          ),
                        ),
                        const SizedBox(width: 10),
                        ValueListenableBuilder<int>(
                          valueListenable: game.comboNotifier,
                          builder: (_, combo, _) {
                            if (combo <= 1) return const SizedBox.shrink();
                            return Column(
                              mainAxisSize: MainAxisSize.min,
                              children: [
                                Container(
                                  padding: const EdgeInsets.symmetric(
                                    horizontal: 6,
                                    vertical: 2,
                                  ),
                                  decoration: BoxDecoration(
                                    color: GamePalette.accentRed,
                                    border: Border.all(
                                      color: GamePalette.white,
                                      width: 2,
                                    ),
                                  ),
                                  child: Text(
                                    'x$combo',
                                    style: _pixelStyle(
                                      size: 12,
                                      color: GamePalette.goldBright,
                                    ),
                                  ),
                                ),
                                const SizedBox(height: 2),
                                ValueListenableBuilder<double>(
                                  valueListenable: game.comboProgressNotifier,
                                  builder: (_, prog, _) => Container(
                                    width: 34,
                                    height: 4,
                                    color: GamePalette.black,
                                    alignment: Alignment.centerLeft,
                                    child: FractionallySizedBox(
                                      widthFactor: prog,
                                      child: Container(
                                        color: GamePalette.goldBright,
                                      ),
                                    ),
                                  ),
                                ),
                              ],
                            );
                          },
                        ),
                        const SizedBox(width: 6),
                        ValueListenableBuilder<bool>(
                          valueListenable: game.feverNotifier,
                          builder: (_, fever, _) {
                            if (!fever) return const SizedBox.shrink();
                            return const _Badge(
                              label: 'FEVER!',
                              color: GamePalette.goldBright,
                            );
                          },
                        ),
                      ],
                    ),
                    const SizedBox(height: 4),
                    ValueListenableBuilder<int>(
                      valueListenable: game.coinsNotifier,
                      builder: (_, coins, _) => Row(
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          Container(
                            width: 14,
                            height: 14,
                            decoration: BoxDecoration(
                              color: GamePalette.goldBright,
                              border: Border.all(color: GamePalette.black, width: 2),
                            ),
                          ),
                          const SizedBox(width: 6),
                          Text(
                            'COINS ${coins.toString().padLeft(3, '0')}',
                            style: _pixelStyle(
                              size: 16,
                              color: GamePalette.goldBright,
                            ),
                          ),
                        ],
                      ),
                    ),
                    const SizedBox(height: 4),
                    ValueListenableBuilder<String>(
                      valueListenable: game.powerUpLabelNotifier,
                      builder: (_, label, _) {
                        if (label.isEmpty) return const SizedBox.shrink();
                        return _Badge(label: label, color: GamePalette.accentCyan);
                      },
                    ),
                  ],
                ),
                Row(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    ValueListenableBuilder<int>(
                      valueListenable: game.bestScoreNotifier,
                      builder: (_, best, _) => Text(
                        'BEST ${best.toString().padLeft(5, '0')}',
                        style: _pixelStyle(size: 18, color: GamePalette.accentCyan),
                      ),
                    ),
                    const SizedBox(width: 10),
                    const Visibility(
                      visible: false,
                      maintainSize: true,
                      maintainAnimation: true,
                      maintainState: true,
                      child: _Badge(label: 'II', color: GamePalette.white),
                    ),
                  ],
                ),
              ],
            ),
          ),
          Positioned(
            top: 44,
            left: 0,
            right: 0,
            child: ValueListenableBuilder<String>(
              valueListenable: game.bannerNotifier,
              builder: (_, banner, _) {
                if (banner.isEmpty) return const SizedBox.shrink();
                return Center(
                  child: Container(
                    padding: const EdgeInsets.symmetric(
                      horizontal: 14,
                      vertical: 5,
                    ),
                    decoration: BoxDecoration(
                      color: GamePalette.panelBg,
                      border: Border.all(
                        color: GamePalette.goldBright,
                        width: 2,
                      ),
                      boxShadow: const [
                        BoxShadow(
                          color: GamePalette.black,
                          offset: Offset(3, 3),
                        ),
                      ],
                    ),
                    child: Text(
                      banner,
                      style: _pixelStyle(
                        size: 14,
                        color: GamePalette.goldBright,
                      ),
                    ),
                  ),
                );
              },
            ),
          ),
        ],
      ),
    );
  }
}

class PauseOverlay extends StatelessWidget {
  final RunnyGame game;

  const PauseOverlay({super.key, required this.game});

  @override
  Widget build(BuildContext context) {
    return _BackKeys(onBack: game.resumeGame, child: Container(
      color: const Color(0x88000000),
      alignment: Alignment.center,
      child: Container(
        width: 280,
        padding: const EdgeInsets.all(18),
        decoration: BoxDecoration(
          color: GamePalette.panelBg,
          border: Border.all(color: GamePalette.white, width: 4),
          boxShadow: const [
            BoxShadow(color: GamePalette.black, offset: Offset(6, 6)),
          ],
        ),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            Row(
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: [
                Text('PAUSED', style: _pixelStyle(size: 18, color: GamePalette.goldBright)),
              ],
            ),
            const SizedBox(height: 16),
            _Btn(
              autofocus: true,
              onTap: game.resumeGame,
              child: Container(
                width: double.infinity,
                alignment: Alignment.center,
                padding: const EdgeInsets.symmetric(vertical: 10),
                decoration: BoxDecoration(
                  color: GamePalette.grassMid,
                  border: Border.all(color: GamePalette.white, width: 3),
                ),
                child: Text('RESUME', style: _pixelStyle(size: 14)),
              ),
            ),
            const SizedBox(height: 8),
            _Btn(
              onTap: game.startGame,
              child: Container(
                alignment: Alignment.center,
                padding: const EdgeInsets.symmetric(vertical: 8),
                decoration: BoxDecoration(
                  color: GamePalette.skyDeep,
                  border: Border.all(color: GamePalette.white, width: 2),
                ),
                child: Text('RESTART', style: _pixelStyle(size: 12)),
              ),
            ),
            _SoundControls(game: game),
            _Btn(
              onTap: game.bankAndMenu,
              child: Container(
                width: double.infinity,
                alignment: Alignment.center,
                padding: const EdgeInsets.symmetric(vertical: 8),
                decoration: BoxDecoration(
                  color: GamePalette.steelDark,
                  border: Border.all(color: GamePalette.white, width: 2),
                ),
                child: Text('BANK & MENU', style: _pixelStyle(size: 12)),
              ),
            ),
          ],
        ),
      ),
    ));
  }
}

class GameOverOverlay extends StatelessWidget {
  final RunnyGame game;

  const GameOverOverlay({super.key, required this.game});

  @override
  Widget build(BuildContext context) {
    final best = game.bestScoreNotifier.value;
    final bonus = game.lastBonusCoins;
    final coinsText = bonus > 0
        ? '${game.coinsNotifier.value} (+$bonus)'
        : game.coinsNotifier.value.toString().padLeft(3, '0');

    return _BackKeys(onBack: game.returnToMenu, child: Center(
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 20),
        child: ConstrainedBox(
          constraints: const BoxConstraints(maxWidth: 330),
          child: Container(
            padding: const EdgeInsets.all(18),
            decoration: BoxDecoration(
              color: GamePalette.panelBg,
              border: Border.all(color: GamePalette.white, width: 4),
              boxShadow: const [
                BoxShadow(
                  color: GamePalette.black,
                  offset: Offset(6, 6),
                ),
              ],
            ),
            child: Column(
              mainAxisSize: MainAxisSize.min,
              children: [
                Text(
                  'GAME OVER',
                  style: _pixelStyle(
                    size: 26,
                    color: GamePalette.accentRed,
                    shadowOffset: 3,
                  ),
                ),
                const SizedBox(height: 12),
                _StatRow(
                  label: 'SCORE',
                  value: game.scoreNotifier.value.toString().padLeft(5, '0'),
                  color: GamePalette.white,
                ),
                const SizedBox(height: 5),
                _StatRow(
                  label: 'COINS',
                  value: coinsText,
                  color: GamePalette.goldBright,
                ),
                const SizedBox(height: 5),
                _StatRow(
                  label: 'BEST',
                  value: best.toString().padLeft(5, '0'),
                  color: GamePalette.accentCyan,
                ),
                if (game.newMilestones.isNotEmpty) ...[
                  const SizedBox(height: 10),
                  _Badge(
                    label: 'BADGE: ${game.newMilestones.join(', ')}',
                    color: GamePalette.goldBright,
                  ),
                ],
                const SizedBox(height: 12),
                for (final m in game.daily.missions) ...[
                  _MissionRow(mission: m),
                  const SizedBox(height: 4),
                ],
                const SizedBox(height: 14),
                Row(
                  mainAxisAlignment: MainAxisAlignment.center,
                  children: [
                    _Btn(
                      autofocus: true,
                      onTap: game.startGame,
                      child: Container(
                        padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 9),
                        decoration: BoxDecoration(
                          color: GamePalette.grassMid,
                          border: Border.all(color: GamePalette.white, width: 3),
                          boxShadow: const [
                            BoxShadow(color: GamePalette.black, offset: Offset(3, 3)),
                          ],
                        ),
                        child: Text(
                          'PLAY AGAIN',
                          style: _pixelStyle(size: 14, color: GamePalette.white),
                        ),
                      ),
                    ),
                    const SizedBox(width: 10),
                    _Btn(
                      onTap: game.returnToMenu,
                      child: Container(
                        padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 9),
                        decoration: BoxDecoration(
                          color: GamePalette.skyDeep,
                          border: Border.all(color: GamePalette.white, width: 3),
                          boxShadow: const [
                            BoxShadow(color: GamePalette.black, offset: Offset(3, 3)),
                          ],
                        ),
                        child: Text(
                          'MENU',
                          style: _pixelStyle(size: 14, color: GamePalette.white),
                        ),
                      ),
                    ),
                  ],
                ),
              ],
            ),
          ),
        ),
      ),
    ));
  }
}

class _StatRow extends StatelessWidget {
  final String label;
  final String value;
  final Color color;

  const _StatRow({
    required this.label,
    required this.value,
    required this.color,
  });

  @override
  Widget build(BuildContext context) {
    return Row(
      mainAxisAlignment: MainAxisAlignment.spaceBetween,
      children: [
        Text(label, style: _pixelStyle(size: 14, color: GamePalette.white)),
        Text(value, style: _pixelStyle(size: 14, color: color)),
      ],
    );
  }
}

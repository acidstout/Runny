import 'dart:async';

import 'package:material_ui/material_ui.dart';
import 'package:url_launcher/url_launcher.dart';

import '../game/daily_system.dart';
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
  bool _showMissions = false;
  bool _showShop = false;
  bool _blinkVisible = true;
  late final Timer _timer;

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
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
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
                      GestureDetector(
                        onTap: () => _openUrl('https://github.com/sidhant947/Runny'),
                        child: const _Badge(
                          label: 'GITHUB',
                          color: GamePalette.white,
                        ),
                      ),
                      GestureDetector(
                        onTap: () => _openUrl('https://ko-fi.com/sidhant947'),
                        child: const _Badge(
                          label: 'BUY ME A COFFEE',
                          color: GamePalette.goldBright,
                        ),
                      ),
                      ValueListenableBuilder<bool>(
                        valueListenable: widget.game.sfxEnabledNotifier,
                        builder: (_, sfxOn, _) => GestureDetector(
                          onTap: widget.game.toggleSfx,
                          child: _Badge(
                            label: sfxOn ? 'SFX' : 'MUTE',
                            color: sfxOn ? GamePalette.accentCyan : GamePalette.steelDark,
                          ),
                        ),
                      ),
                      GestureDetector(
                        onTap: () => setState(() {
                          _showMissions = !_showMissions;
                          if (_showMissions) _showShop = false;
                        }),
                        child: _Badge(
                          label: _showMissions ? 'CLOSE' : 'MISSIONS',
                          color: GamePalette.grassBright,
                        ),
                      ),
                      GestureDetector(
                        onTap: () => setState(() {
                          _showShop = !_showShop;
                          if (_showShop) _showMissions = false;
                        }),
                        child: _Badge(
                          label: _showShop ? 'CLOSE' : 'SHOP',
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
                child: _showMissions
                    ? _MissionsPanel(
                        daily: widget.game.daily,
                        onClose: () => setState(() => _showMissions = false),
                      )
                    : _showShop
                        ? _ShopPanel(
                            game: widget.game,
                            onClose: () => setState(() => _showShop = false),
                          )
                        : _buildMainMenu(),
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
                  size: 48,
                  color: GamePalette.goldBright,
                  shadow: GamePalette.accentRed,
                  shadowOffset: 4,
                ),
              ),
              const SizedBox(height: 4),
              Text(
                'DASH. STOMP. SURVIVE.',
                style: _pixelStyle(size: 12, color: GamePalette.accentCyan),
              ),
            ],
          ),
        ),
        const SizedBox(height: 22),
        GestureDetector(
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
              child: Text(
                'TAP TO PLAY',
                style: _pixelStyle(size: 16, color: GamePalette.white),
              ),
            ),
          ),
        ),
      ],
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
          Text(label, style: _pixelStyle(size: 11, color: color)),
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

  const _HeroPreview({required this.skin, this.pixelSize = 2.0});

  @override
  Widget build(BuildContext context) {
    return CustomPaint(
      size: Size(16 * pixelSize, 16 * pixelSize),
      painter: _HeroPreviewPainter(skin.toPalette(), pixelSize),
    );
  }
}

class _HeroPreviewPainter extends CustomPainter {
  final Map<String, Color> palette;
  final double pixelSize;

  _HeroPreviewPainter(this.palette, this.pixelSize);

  @override
  void paint(Canvas canvas, Size size) {
    final paint = Paint()..isAntiAlias = false;
    for (var y = 0; y < heroPreviewRows.length; y++) {
      final row = heroPreviewRows[y];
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
  bool shouldRepaint(_HeroPreviewPainter oldDelegate) => false;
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
      child: ValueListenableBuilder<int>(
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
                    'SKIN SHOP',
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
                      skin: heroSkins[i],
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
              GestureDetector(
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

    return GestureDetector(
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
            _HeroPreview(skin: skin, pixelSize: 2.0),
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
            GestureDetector(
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

class HudOverlay extends StatelessWidget {
  final RunnyGame game;

  const HudOverlay({super.key, required this.game});

  @override
  Widget build(BuildContext context) {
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
                ValueListenableBuilder<int>(
                  valueListenable: game.bestScoreNotifier,
                  builder: (_, best, _) => Text(
                    'BEST ${best.toString().padLeft(5, '0')}',
                    style: _pixelStyle(size: 18, color: GamePalette.accentCyan),
                  ),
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

    return Center(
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
                const SizedBox(height: 12),
                for (final m in game.daily.missions) ...[
                  _MissionRow(mission: m),
                  const SizedBox(height: 4),
                ],
                const SizedBox(height: 14),
                Row(
                  mainAxisAlignment: MainAxisAlignment.center,
                  children: [
                    GestureDetector(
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
                    GestureDetector(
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
    );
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

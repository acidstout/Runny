import 'dart:async';

import 'package:material_ui/material_ui.dart';
import 'package:url_launcher/url_launcher.dart';

import '../game/daily_system.dart';
import '../game/pixel_art.dart';
import '../game/music.dart';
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
  }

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
                      _MusicButton(game: widget.game),
                      ValueListenableBuilder<bool>(
                        valueListenable: widget.game.sfxEnabledNotifier,
                        builder: (_, sfxOn, _) => GestureDetector(
                          onTap: () => _togglePanel('sound'),
                          child: _Badge(
                            label: _activePanel == 'sound' ? 'CLOSE' : (sfxOn ? 'SFX' : 'SFX OFF'),
                            color: sfxOn ? GamePalette.accentCyan : GamePalette.steelDark,
                          ),
                        ),
                      ),
                      GestureDetector(
                        onTap: () => _togglePanel('missions'),
                        child: _Badge(
                          label: _activePanel == 'missions' ? 'CLOSE' : 'MISSIONS',
                          color: GamePalette.grassBright,
                        ),
                      ),
                      GestureDetector(
                        onTap: () => _togglePanel('upgrades'),
                        child: _Badge(
                          label: _activePanel == 'upgrades' ? 'CLOSE' : 'UPGRADES',
                          color: GamePalette.accentCyan,
                        ),
                      ),
                      GestureDetector(
                        onTap: () => _togglePanel('stats'),
                        child: _Badge(
                          label: _activePanel == 'stats' ? 'CLOSE' : 'STATS',
                          color: GamePalette.steel,
                        ),
                      ),
                      GestureDetector(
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
                  'sound' => Container(
                    width: 310,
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
                            Text('SOUND EFFECTS', style: _pixelStyle(size: 15)),
                            GestureDetector(
                              onTap: () => _togglePanel('sound'),
                              child: const _Badge(label: 'DONE', color: GamePalette.goldBright),
                            ),
                          ],
                        ),
                        const SizedBox(height: 8),
                        _SfxControls(game: widget.game),
                      ],
                    ),
                  ),
                  'missions' => _MissionsPanel(
                      daily: widget.game.daily,
                      onClose: () => setState(() => _activePanel = null),
                    ),
                  'upgrades' => _UpgradesPanel(
                      daily: widget.game.daily,
                      onClose: () => setState(() => _activePanel = null),
                    ),
                  'stats' => _StatsPanel(
                      daily: widget.game.daily,
                      bestScore: widget.game.bestScoreNotifier.value,
                      onClose: () => setState(() => _activePanel = null),
                    ),
                  'shop' => _ShopPanel(
                      game: widget.game,
                      onClose: () => setState(() => _activePanel = null),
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
                'ROYAL FLIGHT',
                style: _pixelStyle(
                  size: 34,
                  color: GamePalette.goldBright,
                  shadow: GamePalette.accentRed,
                  shadowOffset: 4,
                ),
              ),
              const SizedBox(height: 4),
              Text(
                'SLIDE TO FLY  •  LIFT TO HOVER',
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

class _SfxControls extends StatelessWidget {
  final RunnyGame game;
  const _SfxControls({required this.game});

  @override
  Widget build(BuildContext context) => ValueListenableBuilder<bool>(
    valueListenable: game.sfxEnabledNotifier,
    builder: (_, enabled, _) => ValueListenableBuilder<double>(
      valueListenable: game.sfxVolume,
      builder: (_, volume, _) => Row(
        children: [
          GestureDetector(
            onTap: game.toggleSfx,
            child: _Badge(
              label: enabled ? 'SFX ON' : 'SFX OFF',
              color: enabled ? GamePalette.accentCyan : GamePalette.steel,
            ),
          ),
          Expanded(
            child: Slider(
              value: volume,
              divisions: 20,
              activeColor: GamePalette.accentCyan,
              inactiveColor: GamePalette.steel,
              onChanged: enabled ? (v) => game.sfxVolume.value = v : null,
              onChangeEnd: game.saveSfxVolume,
            ),
          ),
          SizedBox(
            width: 40,
            child: Text(
              '${(volume * 100).round()}%',
              textAlign: TextAlign.right,
              style: _pixelStyle(size: 11),
            ),
          ),
        ],
      ),
    ),
  );
}

class _MusicButton extends StatelessWidget {
  final RunnyGame game;
  const _MusicButton({required this.game});

  @override
  Widget build(BuildContext context) => ValueListenableBuilder<MusicChoice>(
    valueListenable: game.music.choice,
    builder: (_, track, _) => GestureDetector(
      onTap: game.cycleMusic,
      child: _Badge(
        label: 'MUSIC: ${track.label}',
        color: track == MusicChoice.off ? GamePalette.steel : GamePalette.goldBright,
      ),
    ),
  );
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

  const _HeroPreview({required this.skin, this.pixelSize = 1.0});

  @override
  Widget build(BuildContext context) {
    return CustomPaint(
      size: Size(heroPreviewRows.first.length * pixelSize, heroPreviewRows.length * pixelSize),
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
                    'ROYAL WARDROBE',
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
              Row(
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  ValueListenableBuilder<bool>(
                    valueListenable: game.winterThemeNotifier,
                    builder: (_, winterOn, _) => GestureDetector(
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
            _HeroPreview(skin: skin),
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
  final VoidCallback onClose;

  const _UpgradesPanel({required this.daily, required this.onClose});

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
                  level: daily.upgradeLevel(spec.id),
                  bank: bank,
                  onBuy: () => daily.buyUpgrade(spec.id),
                ),
                const SizedBox(height: 8),
              ],
              const SizedBox(height: 6),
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
      ),
    );
  }
}

class _UpgradeRow extends StatelessWidget {
  final UpgradeSpec spec;
  final int level;
  final int bank;
  final VoidCallback onBuy;

  const _UpgradeRow({
    required this.spec,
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
              Text(spec.id == 'court' ? courtHints[level] : spec.desc, style: _pixelStyle(size: 9, color: GamePalette.steel)),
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
        GestureDetector(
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

class _FlightControl extends StatefulWidget {
  final RunnyGame game;
  const _FlightControl({required this.game});

  @override
  State<_FlightControl> createState() => _FlightControlState();
}

class _FlightControlState extends State<_FlightControl> {
  int? _pointer;

  void _follow(PointerEvent event) {
    final h = context.size?.height ?? 0;
    if (_pointer == event.pointer && h > 0) {
      widget.game.player.followHeight(event.localPosition.dy / h);
    }
  }

  void _release(PointerEvent event) {
    if (_pointer == event.pointer) _pointer = null;
  }

  @override
  Widget build(BuildContext context) => Listener(
    behavior: HitTestBehavior.opaque,
    onPointerDown: (event) {
      _pointer ??= event.pointer;
      _follow(event);
    },
    onPointerMove: _follow,
    onPointerUp: _release,
    onPointerCancel: _release,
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
        _FlightControl(game: game),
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
    return Container(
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
                _MusicButton(game: game),
              ],
            ),
            const SizedBox(height: 16),
            GestureDetector(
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
            GestureDetector(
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
            _SfxControls(game: game),
            GestureDetector(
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

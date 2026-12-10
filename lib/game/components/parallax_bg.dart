import 'package:flame/components.dart';
import 'package:material_ui/material_ui.dart';

import '../pixel_art.dart';
import '../runny_game.dart';

class _SceneryItem {
  double x;
  final double y;
  final double w;
  final double h;

  _SceneryItem(this.x, this.y, this.w, this.h);
}

class ParallaxBg extends Component with HasGameReference<RunnyGame> {
  final List<_SceneryItem> _clouds = [];
  final List<_SceneryItem> _mountains = [];
  final List<_SceneryItem> _palms = [];
  final Paint _skyPaint = pixelPaint(GamePalette.sky);
  final Paint _horizonPaint = pixelPaint(GamePalette.skyDeep);
  final Paint _starPaint = pixelPaint(GamePalette.white);
  final Paint _speedLinePaint = pixelPaint(const Color(0x55FFFFFF));
  final Paint _spritePaint = pixelPaint();
  double _speedLineOffset = 0;

  static const _stars = <Offset>[
    Offset(32, 22),
    Offset(95, 44),
    Offset(156, 18),
    Offset(220, 56),
    Offset(284, 28),
    Offset(348, 48),
    Offset(412, 20),
    Offset(468, 38),
    Offset(532, 24),
    Offset(600, 52),
  ];

  @override
  Future<void> onLoad() async {
    ensureCoverage();
  }

  void ensureCoverage() {
    _fillLayer(_clouds, 150.0, 22.0, 72, 24, staggerY: true);
    _fillLayer(_mountains, 128.0, 144.0, 128, 72);
    _fillLayer(_palms, 130.0, 136.0, 40, 80, offsetX: 40);
  }

  void _fillLayer(
    List<_SceneryItem> items,
    double spacing,
    double baseY,
    double w,
    double h, {
    bool staggerY = false,
    double offsetX = 0,
  }) {
    final needed = ((game.worldWidth + spacing * 2) / spacing).ceil();
    while (items.length < needed) {
      final i = items.length;
      final x = items.isEmpty ? offsetX : items.last.x + spacing;
      final y = staggerY ? baseY + (i % 2) * 18 : baseY;
      items.add(_SceneryItem(x, y, w, h));
    }
  }

  @override
  void update(double dt) {
    final speed = game.activeScrollSpeed;
    _scrollLayer(_clouds, speed * 0.12 * dt, 150.0);
    _scrollLayer(_mountains, speed * 0.25 * dt, 128.0);
    _scrollLayer(_palms, speed * 0.55 * dt, 130.0);
    _speedLineOffset = (_speedLineOffset + speed * 2.2 * dt) % 120.0;
  }

  void _scrollLayer(List<_SceneryItem> items, double dx, double spacing) {
    if (dx == 0) return;
    var maxX = -9999.0;
    for (final item in items) {
      item.x -= dx;
      if (item.x > maxX) maxX = item.x;
    }
    for (final item in items) {
      if (item.x + item.w < -16) {
        item.x = maxX + spacing;
        maxX = item.x;
      }
    }
  }

  @override
  void render(Canvas canvas) {
    final phase = game.skyPhase;
    _skyPaint.color = switch (phase) {
      SkyPhase.day => GamePalette.sky,
      SkyPhase.sunset => GamePalette.sunsetSky,
      SkyPhase.night => GamePalette.nightSky,
    };
    _horizonPaint.color = switch (phase) {
      SkyPhase.day => GamePalette.skyDeep,
      SkyPhase.sunset => GamePalette.sunsetHorizon,
      SkyPhase.night => GamePalette.nightHorizon,
    };

    canvas.drawRect(
      Rect.fromLTWH(0, 0, game.worldWidth, RunnyGame.groundY),
      _skyPaint,
    );
    canvas.drawRect(
      Rect.fromLTWH(0, RunnyGame.groundY - 36, game.worldWidth, 36),
      _horizonPaint,
    );

    if (phase == SkyPhase.night) {
      for (final star in _stars) {
        if (star.dx < game.worldWidth) {
          canvas.drawRect(Rect.fromLTWH(star.dx, star.dy, 2, 2), _starPaint);
        }
      }
    }

    final art = game.art;
    for (final c in _clouds) {
      art.cloud.render(
        canvas,
        position: Vector2(c.x.roundToDouble(), c.y),
        size: Vector2(c.w, c.h),
        overridePaint: _spritePaint,
      );
    }
    for (final m in _mountains) {
      art.mountain.render(
        canvas,
        position: Vector2(m.x.roundToDouble(), m.y),
        size: Vector2(m.w, m.h),
        overridePaint: _spritePaint,
      );
    }
    for (final p in _palms) {
      art.palm.render(
        canvas,
        position: Vector2(p.x.roundToDouble(), p.y),
        size: Vector2(p.w, p.h),
        overridePaint: _spritePaint,
      );
    }
    if (game.state == GameState.playing &&
        (game.scrollSpeed > 290 || game.isFever)) {
      for (var i = 0; i < 4; i++) {
        final lx = (game.worldWidth - ((_speedLineOffset + i * 95) % (game.worldWidth + 60)));
        final ly = 28.0 + (i * 44.0);
        canvas.drawRect(Rect.fromLTWH(lx.roundToDouble(), ly, 26, 2), _speedLinePaint);
      }
    }
  }
}

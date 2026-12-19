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

class _Snowflake {
  double x;
  double y;
  final double speed;
  final double size;

  _Snowflake(this.x, this.y, this.speed, this.size);
}

class ParallaxBg extends Component with HasGameReference<RunnyGame> {
  final List<_SceneryItem> _clouds = [];
  final List<_SceneryItem> _mountains = [];
  final List<_SceneryItem> _palms = [];
  final List<_Snowflake> _snowflakes = [];
  final Paint _skyPaint = pixelPaint(GamePalette.sky);
  final Paint _horizonPaint = pixelPaint(GamePalette.skyDeep);
  final Paint _starPaint = pixelPaint(GamePalette.white);
  final Paint _snowbankPaint = pixelPaint(GamePalette.mtnCap);
  final Paint _speedLinePaint = pixelPaint(const Color(0x55FFFFFF));
  final Paint _spritePaint = pixelPaint();
  double _speedLineOffset = 0;
  double _castleOffset = 0;
  final _detail = pixelPaint();

  void _castle(Canvas canvas, double x, SkyPhase phase) {
    final night = phase == SkyPhase.night;
    final wall = night ? const Color(0xff736ca6) : const Color(0xffeee0ee);
    final shade = night ? const Color(0xff514987) : const Color(0xffb5addb);
    final roof = night ? const Color(0xffae6caa) : const Color(0xffce719f);
    final glass = night ? const Color(0xffffdf93) : const Color(0xff796eac);
    void box(double a, double b, double w, double h, Color color) {
      canvas.drawRect(Rect.fromLTWH(x + a, b, w, h), _detail..color = color);
    }

    void tower(double left, double top, double width) {
      box(left, top, width, 216 - top, wall);
      box(left + width - 5, top, 5, 216 - top, shade);
      final mid = left + width / 2;
      for (int i = 0; i < 6; i++) {
        final half = (width / 2 + 2) * (6 - i) / 6;
        box(mid - half, top - 4 * (i + 1), half * 2, 4, roof);
        box(mid, top - 4 * (i + 1), half, 4, const Color(0x44342376));
      }
      box(mid - 1, top - 36, 2, 12, shade);
      box(mid + 1, top - 36, 10, 4, roof);
      box(mid + 1, top - 32, 6, 2, roof);
      for (double y = top + 6; y < 200; y += 16) {
        box(mid - 3, y, 4, 8, glass);
        box(mid - 2, y - 2, 2, 2, glass);
      }
    }

    tower(25, 112, 22);
    box(8, 157, 58, 59, shade);
    for (double a = 10; a < 68; a += 8) {
      box(a, 151, 5, 6, shade);
    }
    tower(0, 141, 16);
    tower(54, 133, 16);
  }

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
    if (_snowflakes.isEmpty) {
      for (var i = 0; i < 32; i++) {
        _snowflakes.add(
          _Snowflake(
            (i * 53.0) % game.worldWidth,
            (i * 37.0) % RunnyGame.groundY,
            18.0 + (i % 4) * 9.0,
            i % 3 == 0 ? 3.0 : 2.0,
          ),
        );
      }
    }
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
      final scale = const [1.0, .66, .84, 1.16, .74, .94, .58][i % 7];
      final height = (h * scale).roundToDouble();
      final y = staggerY
          ? baseY + (i * 19) % 46 + (i % 3) * 6
          : baseY + h - height;
      final width = items == _mountains ? w : (w * scale).roundToDouble();
      items.add(_SceneryItem(x, y, width, height));
    }
  }

  @override
  void update(double dt) {
    final speed = game.activeScrollSpeed;
    _scrollLayer(_clouds, speed * 0.12 * dt, 150.0);
    _scrollLayer(_mountains, speed * 0.25 * dt, 128.0);
    _scrollLayer(_palms, speed * 0.55 * dt, 130.0);
    _castleOffset = (_castleOffset + speed * .19 * dt) % 860;
    _speedLineOffset = (_speedLineOffset + speed * 2.2 * dt) % 120.0;
    if (game.winterThemeNotifier.value) {
      final w = game.worldWidth;
      for (final f in _snowflakes) {
        f.y += f.speed * dt;
        f.x -= (14.0 + speed * 0.08) * dt;
        if (f.y >= RunnyGame.groundY) {
          f.y -= RunnyGame.groundY;
        }
        if (f.x < -4) {
          f.x += w + 4;
        } else if (f.x > w + 4) {
          f.x %= w;
        }
      }
    }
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
    final winter = game.winterThemeNotifier.value;
    _skyPaint.color = switch ((phase, winter)) {
      (SkyPhase.day, true) => GamePalette.winterSky,
      (SkyPhase.sunset, true) => GamePalette.winterSunsetSky,
      (SkyPhase.night, true) => GamePalette.nightSky,
      (SkyPhase.day, false) => GamePalette.sky,
      (SkyPhase.sunset, false) => GamePalette.sunsetSky,
      (SkyPhase.night, false) => GamePalette.nightSky,
    };
    _horizonPaint.color = switch ((phase, winter)) {
      (SkyPhase.day, true) => GamePalette.winterHorizon,
      (SkyPhase.sunset, true) => GamePalette.winterSunsetHorizon,
      (SkyPhase.night, true) => GamePalette.winterNightHorizon,
      (SkyPhase.day, false) => GamePalette.skyDeep,
      (SkyPhase.sunset, false) => GamePalette.sunsetHorizon,
      (SkyPhase.night, false) => GamePalette.nightHorizon,
    };

    final glow = switch (phase) {
      SkyPhase.day => const Color(0xfffff2da),
      SkyPhase.sunset => const Color(0xffffc697),
      SkyPhase.night => const Color(0xff9283cf),
    };
    for (int i = 0; i < 18; i++) {
      _detail.color = Color.lerp(_skyPaint.color, glow, i / 22)!;
      canvas.drawRect(Rect.fromLTWH(0, i * 12.0, game.worldWidth, 12), _detail);
    }
    canvas.drawRect(Rect.fromLTWH(0, 180, game.worldWidth, 36), _horizonPaint);
    final moon = phase == SkyPhase.night;
    final sunX = (game.worldWidth * .72).roundToDouble();
    final sunY = phase == SkyPhase.sunset ? 107.0 : 56.0;
    _detail.color = moon ? const Color(0xfffff5df) : const Color(0xffffe7a2);
    for (int i = 0; i < 11; i++) {
      final half = const [
        6,
        10,
        13,
        15,
        16,
        16,
        16,
        15,
        13,
        10,
        6,
      ][i].toDouble();
      canvas.drawRect(
        Rect.fromLTWH(sunX - half, sunY + i * 3, half * 2, 3),
        _detail,
      );
    }
    if (winter) {
      canvas.drawRect(
        Rect.fromLTWH(0, RunnyGame.groundY - 4, game.worldWidth, 4),
        _snowbankPaint,
      );
    }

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
    for (double x = 214 - _castleOffset; x < game.worldWidth; x += 860) {
      if (x > -72) _castle(canvas, x.roundToDouble(), phase);
    }
    for (final m in _mountains) {
      art.mountain.render(
        canvas,
        position: Vector2(m.x.roundToDouble(), m.y),
        size: Vector2(m.w, m.h),
        overridePaint: _spritePaint,
      );
    }
    final treeSprite = winter ? art.pine : art.palm;
    for (final p in _palms) {
      treeSprite.render(
        canvas,
        position: Vector2(p.x.roundToDouble(), p.y),
        size: Vector2(p.w, p.h),
        overridePaint: _spritePaint,
      );
    }
    if (winter) {
      for (final f in _snowflakes) {
        if (f.x < game.worldWidth) {
          canvas.drawRect(
            Rect.fromLTWH(
              f.x.roundToDouble(),
              f.y.roundToDouble(),
              f.size,
              f.size,
            ),
            _starPaint,
          );
        }
      }
    }
    if (game.state == GameState.playing &&
        (game.scrollSpeed > 290 || game.isFever)) {
      for (var i = 0; i < 4; i++) {
        final lx =
            (game.worldWidth -
            ((_speedLineOffset + i * 95) % (game.worldWidth + 60)));
        final ly = 28.0 + (i * 44.0);
        canvas.drawRect(
          Rect.fromLTWH(lx.roundToDouble(), ly, 26, 2),
          _speedLinePaint,
        );
      }
    }
  }
}

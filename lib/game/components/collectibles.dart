import 'dart:math';

import 'package:flame/collisions.dart';
import 'package:flame/components.dart';
import 'package:material_ui/material_ui.dart';

import '../pixel_art.dart';
import '../royal.dart';
import '../runny_game.dart';
import 'player.dart';

enum PowerUpKind { shield, magnet, dash }

class CoinCollectible extends PositionComponent
    with HasGameReference<RunnyGame>, CollisionCallbacks {
  double _animTimer = 0;
  int _frame = 0;
  bool _collected = false;
  final Paint _paint = pixelPaint();

  CoinCollectible({required Vector2 position})
      : super(position: position, size: Vector2(20, 20));

  @override
  Future<void> onLoad() async {
    add(RectangleHitbox(position: Vector2(2, 2), size: Vector2(16, 16)));
  }

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;

    final rider = game.player;
    if (rider.horses > 0 &&
        x + width > rider.x + rider.width &&
        x < rider.x + RoyalArt.front(rider.horses, 0) &&
        y + height > rider.y + 4 && y < rider.y + 30) {
      _collect();
      return;
    }
    if (game.player.magnetTimer > 0) {
      final px = game.player.x + game.player.width / 2;
      final py = game.player.y + game.player.height / 2;
      final cx = x + width / 2;
      final cy = y + height / 2;
      final dx = px - cx;
      final dy = py - cy;
      final dist = sqrt(dx * dx + dy * dy);
      if (dist < 155 && dist > 1) {
        final pull = 360 * dt;
        x += (dx / dist) * pull;
        y += (dy / dist) * pull;
      } else {
        x -= game.scrollSpeed * dt;
      }
    } else {
      x -= game.scrollSpeed * dt;
    }

    if (x + width < -20) {
      removeFromParent();
      return;
    }
    _animTimer += dt;
    if (_animTimer >= 0.09) {
      _animTimer -= 0.09;
      _frame = (_frame + 1) % 4;
    }
  }

  @override
  void onCollisionStart(
    Set<Vector2> intersectionPoints,
    PositionComponent other,
  ) {
    super.onCollisionStart(intersectionPoints, other);
    if (other is Player) _collect();
  }

  void _collect() {
    if (_collected || game.state != GameState.playing) return;
    _collected = true;
    game.collectCoin(x + width / 2, y);
    game.worldLayer.add(
      PixelBurst(
        origin: Vector2(x + width / 2, y + height / 2),
        colors: const [GamePalette.goldBright, GamePalette.white, GamePalette.goldMid],
        count: 8,
        gravity: 260,
        lifeTime: 0.35,
      ),
    );
    removeFromParent();
  }

  @override
  void render(Canvas canvas) {
    game.art.coinFrames[_frame].render(
      canvas,
      size: size,
      overridePaint: _paint,
    );
  }
}

class PowerUpCollectible extends PositionComponent
    with HasGameReference<RunnyGame>, CollisionCallbacks {
  final PowerUpKind kind;
  final double _baseY;
  double _bobTimer = 0;
  bool _collected = false;
  final Paint _paint = pixelPaint();

  PowerUpCollectible({required this.kind, required Vector2 position})
      : _baseY = position.y,
        super(position: position, size: Vector2(22, 22));

  @override
  Future<void> onLoad() async {
    add(RectangleHitbox(position: Vector2(2, 2), size: Vector2(18, 18)));
  }

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;
    x -= game.scrollSpeed * dt;
    _bobTimer += dt * 4.5;
    y = _baseY + sin(_bobTimer) * 4;
    if (x + width < -24) {
      removeFromParent();
    }
  }

  @override
  void onCollisionStart(
    Set<Vector2> intersectionPoints,
    PositionComponent other,
  ) {
    super.onCollisionStart(intersectionPoints, other);
    if (_collected || other is! Player) return;
    _collected = true;
    game.activatePowerUp(kind, x + width / 2, y);
    game.worldLayer.add(
      PixelBurst(
        origin: Vector2(x + width / 2, y + height / 2),
        colors: switch (kind) {
          PowerUpKind.shield => const [GamePalette.accentCyan, GamePalette.white],
          PowerUpKind.magnet => const [GamePalette.accentRed, GamePalette.white],
          PowerUpKind.dash => const [GamePalette.goldBright, GamePalette.accentRed, GamePalette.white],
        },
        count: 10,
        gravity: 160,
        lifeTime: 0.4,
      ),
    );
    removeFromParent();
  }

  @override
  void render(Canvas canvas) {
    final sprite = switch (kind) {
      PowerUpKind.shield => game.art.shieldItem,
      PowerUpKind.magnet => game.art.magnetItem,
      PowerUpKind.dash => game.art.dashItem,
    };
    sprite.render(canvas, size: size, overridePaint: _paint);
  }
}

class FloatingText extends PositionComponent {
  final String text;
  final Color color;
  double _elapsed = 0;
  static const double _duration = 0.55;

  FloatingText({
    required this.text,
    required Vector2 position,
    this.color = GamePalette.goldBright,
  }) : super(position: position);

  @override
  void update(double dt) {
    _elapsed += dt;
    y -= 42 * dt;
    if (_elapsed >= _duration) {
      removeFromParent();
    }
  }

  @override
  void render(Canvas canvas) {
    final painter = TextPainter(
      text: TextSpan(
        text: text,
        style: TextStyle(
          fontFamily: 'monospace',
          fontSize: 11,
          fontWeight: FontWeight.w900,
          color: color,
          shadows: const [
            Shadow(offset: Offset(1.5, 1.5), color: GamePalette.black),
          ],
        ),
      ),
      textDirection: TextDirection.ltr,
    )..layout();
    painter.paint(canvas, Offset(-painter.width / 2, 0));
  }
}

class _PixelParticle {
  double x;
  double y;
  double vx;
  double vy;
  final Color color;
  final double size;

  _PixelParticle(this.x, this.y, this.vx, this.vy, this.color, this.size);
}

class PixelBurst extends Component {
  final List<_PixelParticle> _particles = [];
  final double gravity;
  final double lifeTime;
  double _elapsed = 0;
  final Paint _paint = pixelPaint();

  PixelBurst({
    required Vector2 origin,
    required List<Color> colors,
    required int count,
    required this.gravity,
    required this.lifeTime,
    double speed = 130,
    double particleSize = 4,
  }) {
    final rng = Random();
    for (var i = 0; i < count; i++) {
      final angle = (pi * 2 * i) / count + (rng.nextDouble() - 0.5) * 0.4;
      final mag = speed * (0.6 + rng.nextDouble() * 0.6);
      _particles.add(
        _PixelParticle(
          origin.x,
          origin.y,
          cos(angle) * mag,
          sin(angle) * mag - 40,
          colors[i % colors.length],
          particleSize,
        ),
      );
    }
  }

  @override
  void update(double dt) {
    _elapsed += dt;
    if (_elapsed >= lifeTime) {
      removeFromParent();
      return;
    }
    for (final p in _particles) {
      p.vy += gravity * dt;
      p.x += p.vx * dt;
      p.y += p.vy * dt;
    }
  }

  @override
  void render(Canvas canvas) {
    final scale = (1 - (_elapsed / lifeTime)).clamp(0.25, 1.0);
    for (final p in _particles) {
      final s = (p.size * scale).ceilToDouble();
      _paint.color = p.color;
      canvas.drawRect(
        Rect.fromLTWH(p.x.roundToDouble(), p.y.roundToDouble(), s, s),
        _paint,
      );
    }
  }
}

import 'dart:math';

import 'package:flame/collisions.dart';
import 'package:flame/components.dart';
import 'package:material_ui/material_ui.dart';

import '../pixel_art.dart';
import '../runny_game.dart';
import 'collectibles.dart';

class _Afterimage {
  final double x;
  final double y;
  final int frame;
  final bool grounded;
  double life;

  _Afterimage(this.x, this.y, this.frame, this.grounded, this.life);
}

class Player extends PositionComponent
    with HasGameReference<RunnyGame>, CollisionCallbacks {
  // Exponential tracking reaches 90% of a change in about 105 ms.
  static const double _response = 22;
  double _targetY = 0;

  double velocityY = 0;
  bool isGrounded = true;
  bool hasShield = false;
  int airStompChain = 0;
  double magnetTimer = 0;
  double dashTimer = 0;
  double invulnTimer = 0;

  double _animTimer = 0;
  int _frame = 0;
  double _scaleX = 1.0;
  double _scaleY = 1.0;
  double _trailTimer = 0;

  final List<_Afterimage> _afterimages = [];
  final Paint _paint = pixelPaint();
  final Paint _trailPaint = pixelPaint()
    ..colorFilter = const ColorFilter.mode(
      Color(0x8860E8FF),
      BlendMode.srcATop,
    );
  final Paint _shieldPaint = pixelPaint(GamePalette.accentCyan)
    ..style = PaintingStyle.stroke
    ..strokeWidth = 2;

  Player() : super(size: Vector2(32, 32));

  @override
  Future<void> onLoad() async {
    add(RectangleHitbox(position: Vector2(6, 4), size: Vector2(20, 26)));
    reset();
  }

  void updateHorizontalAnchor() {
    x = min(84.0, game.worldWidth * 0.22);
  }

  void reset() {
    position = Vector2(min(84.0, game.worldWidth * 0.22), RunnyGame.groundY - height);
    _targetY = y;
    velocityY = 0;
    isGrounded = true;
    hasShield = false;
    airStompChain = 0;
    magnetTimer = 0;
    dashTimer = 0;
    invulnTimer = 0;
    _animTimer = 0;
    _frame = 0;
    _scaleX = 1.0;
    _scaleY = 1.0;
    _trailTimer = 0;
    _afterimages.clear();
  }

  void followHeight(double fraction) {
    if (game.state != GameState.playing) return;
    _targetY = (fraction * RunnyGame.worldHeight - height / 2)
        .clamp(0.0, RunnyGame.groundY - height).toDouble();
  }

  void nudge(double distance) {
    followHeight((_targetY + height / 2 + distance) / RunnyGame.worldHeight);
  }

  // Keep the feedback from contacts without moving the finger target.
  void bounce() {
    airStompChain++;
    _scaleX = 0.9;
    _scaleY = 1.1;
  }

  void springLaunch() {
    _spawnDust();
    game.playSfx('spring.wav');
  }

  void takeHit() {
    if (invulnTimer > 0 || dashTimer > 0) return;
    if (hasShield) {
      hasShield = false;
      invulnTimer = game.daily.shieldInvulnDuration;
      game.syncPowerUpHud();
      game.playSfx('shield_break.wav');
      game.worldLayer.add(
        PixelBurst(
          origin: Vector2(x + width / 2, y + height / 2),
          colors: const [GamePalette.accentCyan, GamePalette.white],
          count: 10,
          gravity: 160,
          lifeTime: 0.4,
          speed: 140,
        ),
      );
      return;
    }
    game.triggerGameOver();
  }

  void _spawnDust() {
    game.worldLayer.add(
      PixelBurst(
        origin: Vector2(x + width / 2, y + height - 2),
        colors: const [GamePalette.white, GamePalette.steel],
        count: 4,
        gravity: 90,
        lifeTime: 0.25,
        speed: 55,
        particleSize: 3,
      ),
    );
  }

  @override
  void update(double dt) {
    _scaleX += (1.0 - _scaleX) * min(1.0, 12 * dt);
    _scaleY += (1.0 - _scaleY) * min(1.0, 12 * dt);

    for (final img in _afterimages) {
      img.life -= dt;
    }
    _afterimages.removeWhere((img) => img.life <= 0);

    if (game.state == GameState.start) {
      _advanceAnim(dt, 0.11);
      return;
    }
    if (game.state != GameState.playing) return;

    if (invulnTimer > 0) invulnTimer -= dt;
    if (magnetTimer > 0) {
      magnetTimer = max(0, magnetTimer - dt);
      if (magnetTimer == 0) {
        game.syncPowerUpHud();
      }
    }
    if (dashTimer > 0) {
      dashTimer = max(0, dashTimer - dt);
      if (dashTimer == 0) {
        game.syncPowerUpHud();
      }
    }

    if (dt > 0) {
      final previous = y;
      y += (_targetY - y) * (1 - exp(-_response * dt));
      if ((_targetY - y).abs() < 0.05) y = _targetY;
      velocityY = (y - previous) / dt;
    }
    isGrounded = y >= RunnyGame.groundY - height &&
        game.ground.isGroundAt(x + width / 2);
    if (isGrounded) airStompChain = 0;

    if (game.isFever || dashTimer > 0) {
      _trailTimer += dt;
      if (_trailTimer >= 0.035) {
        _trailTimer = 0;
        _afterimages.add(_Afterimage(x, y, _frame, isGrounded, 0.18));
      }
    }

    if (isGrounded) {
      _advanceAnim(dt, (0.11 * RunnyGame.baseSpeed / game.scrollSpeed).clamp(0.045, 0.11));
    } else {
      // Hold the upright pose instead of looping a somersault.
      _frame = 0;
    }
  }

  void _advanceAnim(double dt, double frameTime) {
    _animTimer += dt;
    if (_animTimer >= frameTime) {
      _animTimer -= frameTime;
      _frame = (_frame + 1) % 4;
    }
  }

  @override
  void render(Canvas canvas) {
    for (final img in _afterimages) {
      final sprites = img.grounded ? game.art.heroRun : game.art.heroFlip;
      sprites[img.frame % sprites.length].render(
        canvas,
        position: Vector2(img.x - x, img.y - y),
        size: size,
        overridePaint: _trailPaint,
      );
    }

    if (invulnTimer > 0 && ((invulnTimer * 18).floor() % 2 == 0)) {
      return;
    }

    canvas.save();
    canvas.translate(width / 2, height);
    canvas.scale(_scaleX, _scaleY);
    canvas.translate(-width / 2, -height);

    final sprites = isGrounded ? game.art.heroRun : game.art.heroFlip;
    sprites[_frame % sprites.length].render(
      canvas,
      size: size,
      overridePaint: _paint,
    );
    canvas.restore();

    if (hasShield) {
      canvas.drawRect(
        const Rect.fromLTWH(-2, -2, 36, 36),
        _shieldPaint,
      );
    }
  }
}

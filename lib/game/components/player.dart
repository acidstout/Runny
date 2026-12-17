import 'dart:math';

import 'package:flame/collisions.dart';
import 'package:flame/components.dart';
import 'package:material_ui/material_ui.dart';

import '../pixel_art.dart';
import '../runny_game.dart';
import 'collectibles.dart';
import 'obstacles.dart';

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
  static const double gravity = 1180;
  static const double jumpVelocity = -410;
  static const double doubleJumpVelocity = -365;
  static const double bounceVelocity = -355;
  static const double springVelocity = -530;
  static const double slamVelocity = 560;

  double velocityY = 0;
  bool isGrounded = true;
  bool hasDoubleJump = true;
  bool hasShield = false;
  bool isSlamming = false;
  int airStompChain = 0;
  double magnetTimer = 0;
  double dashTimer = 0;
  double invulnTimer = 0;

  double _coyoteTimer = 0;
  double _jumpBuffer = 0;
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
    velocityY = 0;
    isGrounded = true;
    hasDoubleJump = true;
    hasShield = false;
    isSlamming = false;
    airStompChain = 0;
    magnetTimer = 0;
    dashTimer = 0;
    invulnTimer = 0;
    _coyoteTimer = 0;
    _jumpBuffer = 0;
    _animTimer = 0;
    _frame = 0;
    _scaleX = 1.0;
    _scaleY = 1.0;
    _trailTimer = 0;
    _afterimages.clear();
  }

  void requestJump() {
    if (isGrounded || _coyoteTimer > 0) {
      velocityY = jumpVelocity;
      isGrounded = false;
      isSlamming = false;
      _coyoteTimer = 0;
      _jumpBuffer = 0;
      hasDoubleJump = true;
      _scaleX = 0.80;
      _scaleY = 1.24;
      _spawnDust();
      game.playSfx('jump.wav');
      return;
    }
    if (hasDoubleJump) {
      velocityY = doubleJumpVelocity;
      hasDoubleJump = false;
      isSlamming = false;
      _jumpBuffer = 0;
      _scaleX = 0.82;
      _scaleY = 1.22;
      _spawnDust();
      game.playSfx('double_jump.wav');
      return;
    }
    _jumpBuffer = 0.1;
  }

  void fastFall() {
    if (isGrounded || isSlamming) return;
    isSlamming = true;
    velocityY = max(velocityY, slamVelocity);
    _scaleX = 0.76;
    _scaleY = 1.28;
    game.playSfx('slam.wav');
  }

  void bounce() {
    velocityY = bounceVelocity;
    isGrounded = false;
    isSlamming = false;
    hasDoubleJump = true;
    airStompChain += 1;
    _scaleX = 0.82;
    _scaleY = 1.22;
  }

  void springLaunch() {
    velocityY = springVelocity;
    isGrounded = false;
    isSlamming = false;
    hasDoubleJump = true;
    _scaleX = 0.74;
    _scaleY = 1.30;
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

  void _onLand(double surfaceY) {
    y = surfaceY - height;
    velocityY = 0;
    if (isSlamming) {
      isSlamming = false;
      _scaleX = 1.34;
      _scaleY = 0.70;
      _spawnDust();
    }
    if (!isGrounded) {
      isGrounded = true;
      hasDoubleJump = true;
      airStompChain = 0;
      _scaleX = 1.24;
      _scaleY = 0.78;
      _spawnDust();
      if (_jumpBuffer > 0) {
        requestJump();
      }
    }
  }

  double? _findSupportY(double prevBottom) {
    final footLeft = x + 8;
    final footRight = x + width - 8;

    for (final child in game.worldLayer.children) {
      if (child is FloatingPlatform) {
        if (footRight >= child.x &&
            footLeft <= child.x + child.width &&
            prevBottom <= child.y + 8 &&
            y + height >= child.y) {
          return child.y;
        }
      } else if (child is CrumblingBridge && !child.fallen) {
        if (footRight >= child.x &&
            footLeft <= child.x + child.width &&
            prevBottom <= child.y + 8 &&
            y + height >= child.y) {
          child.triggerStep();
          return child.y;
        }
      }
    }

    final overGround =
        game.ground.isGroundAt(footLeft) || game.ground.isGroundAt(footRight);
    if (overGround &&
        prevBottom <= RunnyGame.groundY + 10 &&
        y + height >= RunnyGame.groundY) {
      return RunnyGame.groundY;
    }
    return null;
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

    if (_coyoteTimer > 0) _coyoteTimer -= dt;
    if (_jumpBuffer > 0) _jumpBuffer -= dt;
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

    final prevBottom = y + height;
    velocityY += gravity * dt;
    y += velocityY * dt;

    final supportY = velocityY >= 0 ? _findSupportY(prevBottom) : null;
    if (supportY != null) {
      _onLand(supportY);
    } else if (isGrounded) {
      isGrounded = false;
      _coyoteTimer = 0.08;
    }

    if (y > RunnyGame.worldHeight + 16) {
      game.triggerGameOver();
      return;
    }

    if (game.isFever || isSlamming || dashTimer > 0 || velocityY < -420) {
      _trailTimer += dt;
      if (_trailTimer >= 0.035) {
        _trailTimer = 0;
        _afterimages.add(_Afterimage(x, y, _frame, isGrounded, 0.18));
      }
    }

    final frameTime = isGrounded
        ? (0.11 * RunnyGame.baseSpeed / game.scrollSpeed).clamp(0.045, 0.11)
        : 0.05;
    _advanceAnim(dt, frameTime);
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

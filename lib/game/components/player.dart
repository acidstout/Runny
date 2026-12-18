import 'dart:math';

import 'package:flame/collisions.dart';
import 'package:flame/components.dart';
import 'package:material_ui/material_ui.dart';

import '../pixel_art.dart';
import '../runny_game.dart';
import 'collectibles.dart';
import 'obstacles.dart';
import '../royal.dart';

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

  int horses = 0;
  int guards = 0;
  double _clock = 0;

  void restoreEscort() {
    final level = game.daily.upgradeLevel('court');
    horses = min(level, 2);
    guards = max(0, level - 2);
  }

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
    position = Vector2(
      min(84.0, game.worldWidth * 0.22),
      RunnyGame.groundY - height,
    );
    restoreEscort();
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
        .clamp(horses > 0 ? 26.0 : 0.0, RunnyGame.groundY - height)
        .toDouble();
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

  void _defend() {
    final front = x + RoyalArt.front(horses, guards);
    final escort = Rect.fromLTRB(
      x + width,
      y + 5,
      x + RoyalArt.front(horses, min(guards, 1)),
      y + 30,
    );
    final upperGuard = Rect.fromLTRB(front - 22, y - 12, front, y + 14);
    for (final entity in game.worldLayer.children.toList()) {
      if (entity is! PositionComponent || entity.isRemoving) continue;
      if (entity is! SpikeObstacle &&
          entity is! RobotEnemy &&
          entity is! ChargerEnemy &&
          entity is! DroneEnemy)
        continue;
      final hazard = entity.toRect().deflate(4);
      if (!escort.overlaps(hazard) &&
          !(guards == 2 && upperGuard.overlaps(hazard)))
        continue;
      if (guards > 0) {
        _repel(entity);
      } else {
        entity.removeFromParent();
        _loseHorse(min(front, entity.x + entity.width / 2));
        break;
      }
    }
  }

  void _repel(PositionComponent source) {
    if (source.isRemoving) return;
    final image = switch (source) {
      RobotEnemy() => game.art.robotFrames.first,
      DroneEnemy() => game.art.droneFrames.first,
      ChargerEnemy() => game.art.chargerFrames.first,
      _ => game.art.spikes,
    };
    source.removeFromParent();
    game.worldLayer.add(RepelledHazard(image, source, game.worldWidth));
    _impact(source.x + source.width / 2, source.y + source.height / 2, true);
  }

  void _loseHorse(double wx) {
    horses--;
    invulnTimer = 1.15;
    _impact(wx, y + 14, false);
  }

  void _impact(double wx, double wy, bool blocked) {
    game.playSfx(blocked ? 'stomp.wav' : 'shield_break.wav');
    game.worldLayer.add(
      FloatingText(
        text: blocked ? 'BLOCK!' : 'HORSE RETREATS',
        position: Vector2(wx, max(12.0, wy - 19)),
        color: GamePalette.goldBright,
      ),
    );
    game.worldLayer.add(
      PixelBurst(
        origin: Vector2(wx, wy),
        colors: const [GamePalette.goldBright, GamePalette.white],
        count: 10,
        gravity: 120,
        lifeTime: 0.4,
        speed: 110,
      ),
    );
  }

  void takeHit(PositionComponent source) {
    if (invulnTimer > 0 || dashTimer > 0) return;
    if (guards > 0) {
      _repel(source);
      return;
    }
    if (horses > 0) {
      _loseHorse(x + width);
      return;
    }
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

    if (game.state == GameState.start || game.state == GameState.playing) {
      _clock += dt;
    }
    if (game.state == GameState.start) {
      restoreEscort();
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
    isGrounded =
        y >= RunnyGame.groundY - height &&
        game.ground.isGroundAt(x + width / 2);
    if (isGrounded) airStompChain = 0;
    if (horses > 0 && invulnTimer <= 0 && dashTimer <= 0) _defend();

    if (horses == 0 && (game.isFever || dashTimer > 0)) {
      _trailTimer += dt;
      if (_trailTimer >= 0.035) {
        _trailTimer = 0;
        _afterimages.add(_Afterimage(x, y, _frame, isGrounded, 0.18));
      }
    }

    if (isGrounded) {
      _advanceAnim(
        dt,
        (0.11 * RunnyGame.baseSpeed / game.scrollSpeed).clamp(0.045, 0.11),
      );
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

    final riding = horses > 0;
    final top = riding ? -24.0 : 0.0;
    final side = riding ? 40.0 : width;
    game.art.royal.draw(canvas, horses, guards, _clock);
    canvas.save();
    if (!riding) {
      canvas.translate(width / 2, height);
      canvas.scale(_scaleX, _scaleY);
      canvas.translate(-width / 2, -height);
    }
    final sprites = isGrounded && !riding
        ? game.art.heroRun
        : game.art.heroFlip;
    sprites[_frame % sprites.length].render(
      canvas,
      position: Vector2((width - side) / 2, top),
      size: Vector2.all(side),
      overridePaint: _paint,
    );
    canvas.restore();
    if (game.currentSkin.sparkles) {
      drawStarlight(canvas, (width-side)/2, top, side, _clock);
    }
    if (hasShield || invulnTimer > 0) {
      final aura = Rect.fromLTRB(
        (width - side) / 2 - 3,
        top - 2,
        (width + side) / 2 + 3,
        height + 2,
      );
      _shieldPaint.color = hasShield
          ? GamePalette.accentCyan
          : GamePalette.white.withValues(alpha: .5);
      canvas.drawRRect(
        RRect.fromRectAndRadius(aura, const Radius.circular(9)),
        _shieldPaint,
      );
    }
  }
}

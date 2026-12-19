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
  static const double gravity = 1180;
  static const double jumpVelocity = -410;
  static const double doubleJumpVelocity = -365;
  static const int airJumps = 2; // double jump + triple jump
  static const double bounceVelocity = -355;
  static const double springVelocity = -530;
  static const double slamVelocity = 560;

  int horses = 0;
  int guards = 0;
  double _clock = 0;

  /// One horse from the first Royal Escort level, a guard from the second; none in
  /// classic mode.
  void restoreEscort() {
    final level = game.princessMode.value ? game.daily.upgradeLevel('court') : 0;
    horses = level >= 1 ? 1 : 0;
    guards = level >= 2 ? 1 : 0;
  }

  double velocityY = 0;
  bool isGrounded = true;
  int airJumpsLeft = airJumps;
  bool isSlamming = false;
  bool hasShield = false;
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
    position = Vector2(
      min(84.0, game.worldWidth * 0.22),
      RunnyGame.groundY - height,
    );
    restoreEscort();
    velocityY = 0;
    isGrounded = true;
    airJumpsLeft = airJumps;
    isSlamming = false;
    _coyoteTimer = 0;
    _jumpBuffer = 0;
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

  /// Jump from the ground, then a double and a triple jump in the air.
  void requestJump() {
    if (isGrounded || _coyoteTimer > 0) {
      velocityY = jumpVelocity;
      isGrounded = false;
      isSlamming = false;
      _coyoteTimer = 0;
      _jumpBuffer = 0;
      airJumpsLeft = airJumps;
      _scaleX = 0.80;
      _scaleY = 1.24;
      _spawnDust();
      game.playSfx('jump.wav');
      return;
    }
    if (airJumpsLeft > 0) {
      velocityY = doubleJumpVelocity;
      airJumpsLeft--;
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
    airJumpsLeft = airJumps;
    airStompChain++;
    _scaleX = 0.82;
    _scaleY = 1.22;
  }

  void springLaunch() {
    velocityY = springVelocity;
    isGrounded = false;
    isSlamming = false;
    airJumpsLeft = airJumps;
    _scaleX = 0.74;
    _scaleY = 1.30;
    _spawnDust();
    game.playSfx('spring.wav');
  }

  /// Landing on an enemy from above (or touching it while dashing) defeats it and
  /// bounces the party up. Side and underneath contact is damage, see _defend.
  bool tryStomp(PositionComponent enemy) {
    if (enemy.isRemoving || game.state != GameState.playing) return false;
    final double depth;
    final int bonus;
    final double speed;
    final List<Color> colors;
    switch (enemy) {
      case RobotEnemy():
        depth = .72;
        bonus = 50;
        speed = 95;
        colors = const [GamePalette.white, GamePalette.steel, GamePalette.steelDark];
      case DroneEnemy():
        depth = .78;
        bonus = 75;
        speed = 105;
        colors = const [GamePalette.white, GamePalette.goldBright, GamePalette.steel];
      case ChargerEnemy():
        depth = .78;
        bonus = 80;
        speed = 110;
        colors = const [GamePalette.accentRed, GamePalette.goldBright, GamePalette.white];
      default:
        return false;
    }
    final fromAbove =
        velocityY > 0 && y + height <= enemy.y + enemy.height * depth;
    if (dashTimer <= 0 && !fromAbove) return false;
    bounce();
    game.defeatRobot(enemy.x + enemy.width / 2, enemy.y, baseBonus: bonus);
    game.worldLayer.add(
      PixelBurst(
        origin: Vector2(enemy.x + enemy.width / 2, enemy.y + enemy.height / 2),
        colors: colors,
        count: 10,
        gravity: -40,
        lifeTime: 0.42,
        speed: speed,
        particleSize: 6,
      ),
    );
    enemy.removeFromParent();
    return true;
  }

  // Check a moving hazard against a stationary target in party coordinates.
  // Intersect the horizontal and vertical overlap intervals over one frame.
  bool _crosses(Rect from, Rect to, Rect target) {
    double enter = 0, leave = 1;
    bool axis(double v, double delta, double lo, double hi) {
      if (delta.abs() < 1e-8) return v > lo && v < hi;
      final a = (lo - v) / delta, b = (hi - v) / delta;
      enter = max(enter, min(a, b));
      leave = min(leave, max(a, b));
      return enter < leave;
    }

    return axis(
          from.left,
          to.left - from.left,
          target.left - from.width,
          target.right,
        ) &&
        axis(
          from.top,
          to.top - from.top,
          target.top - from.height,
          target.bottom,
        );
  }

  bool _blocked(Rect from, Rect to) {
    // Only the forward face of each shield intercepts. Once a hazard
    // passes the shield it can still reach the party from above or below.
    for (var row = 0; row < guards; row++) {
      final face = RoyalArt.front(horses, row + 1) - 2;
      if (from.left < face || to.left > face || to.left >= from.left) continue;
      final t = (from.left - face) / (from.left - to.left);
      final top = from.top + (to.top - from.top) * t;
      if (top < RoyalArt.ry(31.0 - row * 16) &&
          top + from.height > RoyalArt.ry(2.0 - row * 16)) {
        return true;
      }
    }
    return false;
  }

  void _defend(double oldY) {
    final riding = horses > 0;
    final princess = riding
        ? const Rect.fromLTRB(6, -13, 27, 19)
        : const Rect.fromLTRB(6, 4, 26, 30);
    // The carriage body: it matters now that the party can land on spikes.
    final coach = Rect.fromLTRB(RoyalArt.rx(-8), RoyalArt.ry(16), RoyalArt.rx(40), 31);
    for (final entity in game.worldLayer.children.toList()) {
      if (entity is! MovingHazard || entity.isRemoving) continue;
      final bounds = entity.toRect();
      final start = (entity.previousBounds ?? bounds)
          .deflate(5)
          .translate(-x, -oldY);
      final end = bounds.deflate(5).translate(-x, -y);
      if (min(start.left, end.left) > RoyalArt.front(horses, guards) ||
          max(start.right, end.right) < 0) {
        continue;
      }
      if (_blocked(start, end)) {
        _repel(entity);
        continue;
      }
      if (invulnTimer > 0 || dashTimer > 0) continue;
      var hit =
          _crosses(start, end, princess) ||
          (riding && _crosses(start, end, coach));
      if (!hit && riding) {
        const l = RoyalArt.horseLeft, s = RoyalArt.horseShift;
        Rect part(double x0, double y0, double x1, double y1) => Rect.fromLTRB(
          RoyalArt.rx(l + x0, s),
          RoyalArt.ry(y0),
          RoyalArt.rx(l + x1, s),
          RoyalArt.ry(y1),
        );
        hit =
            _crosses(start, end, part(5, 9, 27, 26)) ||
            _crosses(start, end, part(21, 4, 34, 16));
      }
      if (hit) {
        if (tryStomp(entity)) continue;
        entity.removeFromParent();
        _takeHit(bounds.center.dx);
        if (game.state != GameState.playing) return;
      }
    }
  }

  void _repel(PositionComponent source) {
    if (source.isRemoving) return;
    final image = switch (source) {
      RobotEnemy() => game.art.robotFrames.first,
      DroneEnemy flyer => flyer.spriteFor(game.art),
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

  void _takeHit(double hitX) {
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
    if (horses > 0) {
      _loseHorse(hitX);
      return;
    }
    game.triggerGameOver();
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
      airJumpsLeft = airJumps;
      airStompChain = 0;
      _scaleX = 1.24;
      _scaleY = 0.78;
      _spawnDust();
      if (_jumpBuffer > 0) requestJump();
    }
  }

  double? _findSupportY(double prevBottom) {
    final footLeft = x + 8;
    final footRight = x + width - 8;
    for (final child in game.worldLayer.children) {
      if (child is FloatingPlatform ||
          (child is CrumblingBridge && !child.fallen)) {
        final p = child as PositionComponent;
        if (footRight >= p.x &&
            footLeft <= p.x + p.width &&
            prevBottom <= p.y + 8 &&
            y + height >= p.y) {
          if (child is CrumblingBridge) child.triggerStep();
          return p.y;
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

    final previous = y;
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
    _defend(previous);
    if (game.state != GameState.playing) return;

    if (horses == 0 &&
        (game.isFever || isSlamming || dashTimer > 0 || velocityY < -420)) {
      _trailTimer += dt;
      if (_trailTimer >= 0.035) {
        _trailTimer = 0;
        _afterimages.add(_Afterimage(x, y, _frame, isGrounded, 0.18));
      }
    }

    _advanceAnim(
      dt,
      isGrounded
          ? (0.11 * RunnyGame.baseSpeed / game.scrollSpeed).clamp(0.045, 0.11)
          : 0.05,
    );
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

    if (!game.princessMode.value) {
      // Classic runner: tumbling flips in the air, blinking while invulnerable.
      if (invulnTimer > 0 && (invulnTimer * 18).floor() % 2 == 0) return;
      canvas.save();
      canvas.translate(width / 2, height);
      canvas.scale(_scaleX, _scaleY);
      canvas.translate(-width / 2, -height);
      final frames = isGrounded ? game.art.heroRun : game.art.heroFlip;
      frames[_frame % frames.length].render(canvas, size: size, overridePaint: _paint);
      canvas.restore();
      if (hasShield) {
        canvas.drawRect(const Rect.fromLTWH(-2, -2, 36, 36), _shieldPaint);
      }
      return;
    }

    final riding = horses > 0;
    // She sits on the smaller coach.
    final top = riding ? -19.0 : 0.0;
    final side = riding ? 40.0 : width;
    game.art.royal.draw(canvas, horses, guards, _clock);
    canvas.save();
    if (!riding) {
      canvas.translate(width / 2, height);
      canvas.scale(_scaleX, _scaleY);
      canvas.translate(-width / 2, -height);
    }
    final sprites = isGrounded && !riding ? game.art.heroRun : game.art.heroFlip;
    sprites[_frame % sprites.length].render(
      canvas,
      position: Vector2((width - side) / 2, top),
      size: Vector2.all(side),
      overridePaint: _paint,
    );
    canvas.restore();
    if (game.currentSkin.sparkles) {
      drawStarlight(canvas, (width - side) / 2, top, side, _clock);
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

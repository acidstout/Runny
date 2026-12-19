import 'dart:math';

import 'package:flame/collisions.dart';
import 'package:flame/components.dart';
import 'package:material_ui/material_ui.dart';

import '../pixel_art.dart';
import '../runny_game.dart';
import 'collectibles.dart';
import 'player.dart';

void _checkNearMiss(
  RunnyGame game,
  double ox,
  double oy,
  double ow,
  bool alreadyGrazed,
  void Function() markGrazed,
) {
  if (alreadyGrazed || game.state != GameState.playing) return;
  final p = game.player;
  if (ox + ow < p.x && ox + ow >= p.x - 16) {
    final gap = oy - (p.y + p.height);
    if (gap >= -8 && gap <= 26) {
      markGrazed();
      game.triggerNearMiss(p.x + p.width / 2, p.y);
    }
  }
}

// A deflected enemy is only a visual effect. It cannot hit the party again.
class RepelledHazard extends SpriteComponent {
  final double travelX;
  final double rise;
  final double startX;
  final double startY;
  double elapsed = 0;

  RepelledHazard(Sprite image, PositionComponent source, double worldWidth)
    : startX = source.x + source.width / 2,
      startY = source.y + source.height / 2,
      travelX = max(220.0, worldWidth - source.x + 40),
      rise = min(106.0, source.y * 0.62),
      super(
        sprite: image,
        anchor: Anchor.center,
        size: source.size.clone(),
        position: source.position + source.size / 2,
      );

  @override
  void update(double dt) {
    elapsed += dt;
    final t = min(1.0, elapsed / 0.85);
    position.setValues(
      startX + travelX * t,
      startY - rise * 4 * t * (1 - t) - 25 * t,
    );
    angle = t * 3 * pi;
    scale.setAll(1 - 0.92 * t);
    if (t >= 1) removeFromParent();
  }
}

// World components move before the player. Keep their starting positions
// so a quick swipe cannot skip over an enemy between frames.
mixin MovingHazard on PositionComponent {
  Rect? previousBounds;
}

class SpikeObstacle extends PositionComponent
    with HasGameReference<RunnyGame>, CollisionCallbacks, MovingHazard {
  final Paint _paint = pixelPaint();
  bool _grazed = false;

  SpikeObstacle({required Vector2 position})
    : super(position: position, size: Vector2(32, 24));

  @override
  Future<void> onLoad() async {
    add(RectangleHitbox(position: Vector2(6, 6), size: Vector2(20, 18)));
  }

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;
    previousBounds = toRect();
    x -= game.scrollSpeed * dt;
    _checkNearMiss(game, x, y, width, _grazed, () => _grazed = true);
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
    if (!isRemoving && other is Player && game.state == GameState.playing) {
      _grazed = true;
      // Player handles damage against the visible party, not the carriage.
    }
  }

  @override
  void render(Canvas canvas) {
    game.art.spikes.render(canvas, size: size, overridePaint: _paint);
  }
}

class RobotEnemy extends PositionComponent
    with HasGameReference<RunnyGame>, CollisionCallbacks, MovingHazard {
  double _animTimer = 0;
  int _frame = 0;
  bool _defeated = false;
  bool _grazed = false;
  final Paint _paint = pixelPaint();

  final double _restY;
  double _hopTime = 0;

  RobotEnemy({required Vector2 position})
    : _restY = position.y,
      super(position: position, size: Vector2(32, 32));

  @override
  Future<void> onLoad() async {
    add(RectangleHitbox(position: Vector2(4, 4), size: Vector2(24, 26)));
  }

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;
    previousBounds = toRect();
    x -= (game.scrollSpeed + 28) * dt;
    _hopTime += dt;
    // A four-pixel hop followed by a short rest.
    y = _restY - 4 * max(0.0, sin(_hopTime * 4.2));
    _checkNearMiss(game, x, y, width, _grazed, () => _grazed = true);
    if (x + width < -32) {
      removeFromParent();
      return;
    }
    _animTimer += dt;
    if (_animTimer >= 0.16) {
      _animTimer -= 0.16;
      _frame = (_frame + 1) % 2;
    }
  }

  @override
  void onCollisionStart(
    Set<Vector2> intersectionPoints,
    PositionComponent other,
  ) {
    super.onCollisionStart(intersectionPoints, other);
    if (isRemoving ||
        _defeated ||
        other is! Player ||
        game.state != GameState.playing) {
      return;
    }
    _grazed = true;
    if (other.dashTimer > 0) {
      _defeated = true;
      other.bounce();
      game.defeatRobot(x + width / 2, y);
      game.worldLayer.add(
        PixelBurst(
          origin: Vector2(x + width / 2, y + height / 2),
          colors: const [
            GamePalette.white,
            GamePalette.steel,
            GamePalette.steelDark,
          ],
          count: 10,
          gravity: -40,
          lifeTime: 0.42,
          speed: 95,
          particleSize: 6,
        ),
      );
      removeFromParent();
    }
  }

  @override
  void render(Canvas canvas) {
    game.art.robotFrames[_frame].render(
      canvas,
      size: size,
      overridePaint: _paint,
    );
  }
}

enum Flyer { drone, flutter, jelly }

class DroneEnemy extends PositionComponent
    with HasGameReference<RunnyGame>, CollisionCallbacks, MovingHazard {
  final double _baseY;
  double _animTimer = 0;
  double _bobTimer;
  final Flyer kind;
  final double amplitude;
  final double frequency;
  Sprite spriteFor(PixelArtBank art) => switch (kind) {
    Flyer.drone => art.droneFrames[_frame],
    Flyer.flutter => art.flutterFrames[_frame],
    Flyer.jelly => art.jellyFrames[_frame],
  };
  int _frame = 0;
  bool _defeated = false;
  bool _grazed = false;
  final Paint _paint = pixelPaint();

  DroneEnemy({
    required Vector2 position,
    this.kind = Flyer.drone,
    this.amplitude = 10,
    this.frequency = 4,
    double phase = 0,
  }) : _baseY = position.y,
       _bobTimer = phase,
       super(position: position, size: Vector2(32, 24));

  @override
  Future<void> onLoad() async {
    add(RectangleHitbox(position: Vector2(4, 4), size: Vector2(24, 18)));
  }

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;
    previousBounds = toRect();
    x -= (game.scrollSpeed + (kind == Flyer.drone ? 42 : 0)) * dt;
    _bobTimer += dt * frequency;
    y = _baseY + sin(_bobTimer) * amplitude;
    _checkNearMiss(game, x, y, width, _grazed, () => _grazed = true);
    if (x + width < -32) {
      removeFromParent();
      return;
    }
    _animTimer += dt;
    final period = switch (kind) {
      Flyer.drone => .08,
      Flyer.flutter => .14,
      Flyer.jelly => .32,
    };
    if (_animTimer >= period) {
      _animTimer -= period;
      _frame = (_frame + 1) % 2;
    }
  }

  @override
  void onCollisionStart(
    Set<Vector2> intersectionPoints,
    PositionComponent other,
  ) {
    super.onCollisionStart(intersectionPoints, other);
    if (isRemoving ||
        _defeated ||
        other is! Player ||
        game.state != GameState.playing) {
      return;
    }
    _grazed = true;
    if (other.dashTimer > 0) {
      _defeated = true;
      other.bounce();
      game.defeatRobot(x + width / 2, y, baseBonus: 75);
      game.worldLayer.add(
        PixelBurst(
          origin: Vector2(x + width / 2, y + height / 2),
          colors: const [
            GamePalette.white,
            GamePalette.goldBright,
            GamePalette.steel,
          ],
          count: 10,
          gravity: -40,
          lifeTime: 0.42,
          speed: 105,
          particleSize: 6,
        ),
      );
      removeFromParent();
    }
  }

  @override
  void render(Canvas canvas) {
    spriteFor(game.art).render(canvas, size: size, overridePaint: _paint);
  }
}

class ChargerEnemy extends PositionComponent
    with HasGameReference<RunnyGame>, CollisionCallbacks, MovingHazard {
  double _animTimer = 0;
  int _frame = 0;
  bool _defeated = false;
  bool _grazed = false;
  final Paint _paint = pixelPaint();

  ChargerEnemy({required Vector2 position})
    : super(position: position, size: Vector2(32, 22));

  @override
  Future<void> onLoad() async {
    add(RectangleHitbox(position: Vector2(4, 2), size: Vector2(24, 18)));
  }

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;
    previousBounds = toRect();
    final distToPlayer = x - (game.player.x + game.player.width);
    final extraSpeed = (distToPlayer > 0 && distToPlayer < 210) ? 105.0 : 32.0;
    x -= (game.scrollSpeed + extraSpeed) * dt;
    _checkNearMiss(game, x, y, width, _grazed, () => _grazed = true);
    if (x + width < -32) {
      removeFromParent();
      return;
    }
    _animTimer += dt;
    if (_animTimer >= 0.08) {
      _animTimer -= 0.08;
      _frame = (_frame + 1) % 2;
    }
  }

  @override
  void onCollisionStart(
    Set<Vector2> intersectionPoints,
    PositionComponent other,
  ) {
    super.onCollisionStart(intersectionPoints, other);
    if (isRemoving ||
        _defeated ||
        other is! Player ||
        game.state != GameState.playing) {
      return;
    }
    _grazed = true;
    if (other.dashTimer > 0) {
      _defeated = true;
      other.bounce();
      game.defeatRobot(x + width / 2, y, baseBonus: 80);
      game.worldLayer.add(
        PixelBurst(
          origin: Vector2(x + width / 2, y + height / 2),
          colors: const [
            GamePalette.accentRed,
            GamePalette.goldBright,
            GamePalette.white,
          ],
          count: 10,
          gravity: -40,
          lifeTime: 0.42,
          speed: 110,
          particleSize: 6,
        ),
      );
      removeFromParent();
    }
  }

  @override
  void render(Canvas canvas) {
    game.art.chargerFrames[_frame].render(
      canvas,
      size: size,
      overridePaint: _paint,
    );
  }
}

class SpringPad extends PositionComponent
    with HasGameReference<RunnyGame>, CollisionCallbacks {
  bool _extended = false;
  double _resetTimer = 0;
  final Paint _paint = pixelPaint();

  SpringPad({required Vector2 position})
    : super(position: position, size: Vector2(32, 24));

  @override
  Future<void> onLoad() async {
    add(RectangleHitbox(position: Vector2(4, 8), size: Vector2(24, 16)));
  }

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;
    x -= game.scrollSpeed * dt;
    if (_extended) {
      _resetTimer -= dt;
      if (_resetTimer <= 0) {
        _extended = false;
      }
    }
    if (x + width < -32) {
      removeFromParent();
    }
  }

  @override
  void onCollisionStart(
    Set<Vector2> intersectionPoints,
    PositionComponent other,
  ) {
    super.onCollisionStart(intersectionPoints, other);
    if (other is Player && game.state == GameState.playing) {
      _extended = true;
      _resetTimer = 0.25;
      other.springLaunch();
    }
  }

  @override
  void render(Canvas canvas) {
    game.art.springFrames[_extended ? 1 : 0].render(
      canvas,
      size: size,
      overridePaint: _paint,
    );
  }
}

class FloatingPlatform extends PositionComponent
    with HasGameReference<RunnyGame> {
  final Paint _paint = pixelPaint();

  FloatingPlatform({required Vector2 position, double width = 64})
    : super(position: position, size: Vector2(width, 14));

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;
    x -= game.scrollSpeed * dt;
    if (x + width < -32) {
      removeFromParent();
    }
  }

  @override
  void render(Canvas canvas) {
    final tile = game.art.platformTile;
    for (var ox = 0.0; ox < width; ox += 32) {
      final w = min(32.0, width - ox);
      tile.render(
        canvas,
        position: Vector2(ox, 0),
        size: Vector2(w, height),
        overridePaint: _paint,
      );
    }
  }
}

class CrumblingBridge extends PositionComponent
    with HasGameReference<RunnyGame> {
  final Paint _paint = pixelPaint();
  bool _triggered = false;
  bool fallen = false;
  double _dropTimer = 0.35;
  double _fallVelocity = 0;

  CrumblingBridge({required Vector2 position, double width = 48})
    : super(position: position, size: Vector2(width, 10));

  void triggerStep() {
    _triggered = true;
  }

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;
    x -= game.scrollSpeed * dt;
    if (_triggered && !fallen) {
      _dropTimer -= dt;
      if (_dropTimer <= 0) {
        fallen = true;
        game.worldLayer.add(
          PixelBurst(
            origin: Vector2(x + width / 2, y + height / 2),
            colors: const [GamePalette.trunk, GamePalette.dirtOrange],
            count: 6,
            gravity: 340,
            lifeTime: 0.4,
            speed: 80,
          ),
        );
      }
    }
    if (fallen) {
      _fallVelocity += 900 * dt;
      y += _fallVelocity * dt;
    }
    if (x + width < -32 || y > RunnyGame.worldHeight + 24) {
      removeFromParent();
    }
  }

  @override
  void render(Canvas canvas) {
    final shakeX = (_triggered && !fallen)
        ? (((_dropTimer * 60).floor() % 2 == 0) ? 1.0 : -1.0)
        : 0.0;
    final tile = game.art.bridgeTile;
    for (var ox = 0.0; ox < width; ox += 24) {
      final w = min(24.0, width - ox);
      tile.render(
        canvas,
        position: Vector2(ox + shakeX, 0),
        size: Vector2(w, height),
        overridePaint: _paint,
      );
    }
  }
}

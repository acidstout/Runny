import 'dart:math';

import 'package:flame/components.dart';
import 'package:material_ui/material_ui.dart';

import '../pixel_art.dart';
import '../runny_game.dart';
import 'collectibles.dart';
import 'obstacles.dart';

enum ChunkType {
  coinWave,
  riverArc,
  spikeHurdle,
  robotBounce,
  doubleSpikes,
  riverThenBot,
  twinRivers,
  gauntlet,
  springSkyTrail,
  dronePatrol,
  elevatedPlatform,
  spikeDroneCombo,
  crumblingRiver,
  chargerAmbush,
  flutterPass,
  jellyPass,
  skyRibbon,
}

class GroundSegment {
  double x;
  double width;

  GroundSegment(this.x, this.width);
}

class GroundManager extends Component with HasGameReference<RunnyGame> {
  static const double tileWidth = 32;
  static const double tileHeight = 54;
  static const double riverTopOffset = 12;
  static const double riverHeight = 42;

  final List<GroundSegment> segments = [];
  Random _rng = Random();
  final Paint _tilePaint = pixelPaint();

  final _recent = <ChunkType>[];
  int _chunkCount = 0;

  void reset([int? seed]) {
    segments.clear();
    _recent.clear();
    _chunkCount = 0;
    _rng = seed != null ? Random(seed) : Random();
    final initialWidth = max(tileWidth * 18, game.worldWidth + tileWidth * 2);
    segments.add(GroundSegment(0, initialWidth));
  }

  bool isGroundAt(double x) {
    for (final seg in segments) {
      if (x >= seg.x && x <= seg.x + seg.width) {
        return true;
      }
    }
    return false;
  }

  @override
  void update(double dt) {
    if (game.state != GameState.playing) return;

    final dx = game.scrollSpeed * dt;
    for (final seg in segments) {
      seg.x -= dx;
    }
    segments.removeWhere((seg) => seg.x + seg.width < -64);

    while (_rightmostEdge() < game.worldWidth + 220) {
      spawnNextChunk();
    }
  }

  double _rightmostEdge() {
    if (segments.isEmpty) return 0;
    final last = segments.last;
    return last.x + last.width;
  }

  ChunkType _pickNextChunk() {
    final List<ChunkType> pool;
    if (_chunkCount < 2) {
      pool = [
        ChunkType.coinWave,
        ChunkType.riverArc,
        ChunkType.spikeHurdle,
        ChunkType.robotBounce,
        ChunkType.springSkyTrail,
      ];
    } else if (game.runTime < 25) {
      pool = [
        ChunkType.coinWave,
        ChunkType.riverArc,
        ChunkType.spikeHurdle,
        ChunkType.robotBounce,
        ChunkType.doubleSpikes,
        ChunkType.riverThenBot,
        ChunkType.twinRivers,
        ChunkType.gauntlet,
        ChunkType.springSkyTrail,
        ChunkType.dronePatrol,
      ];
    } else if (game.runTime < 50) {
      pool = [
        ChunkType.coinWave,
        ChunkType.riverArc,
        ChunkType.spikeHurdle,
        ChunkType.robotBounce,
        ChunkType.doubleSpikes,
        ChunkType.riverThenBot,
        ChunkType.twinRivers,
        ChunkType.gauntlet,
        ChunkType.springSkyTrail,
        ChunkType.dronePatrol,
        ChunkType.elevatedPlatform,
        ChunkType.spikeDroneCombo,
      ];
    } else {
      pool = ChunkType.values.toList();
    }

    if (_chunkCount >= 2 && game.runTime < 50) {
      pool.addAll([
        ChunkType.flutterPass,
        ChunkType.jellyPass,
        ChunkType.skyRibbon,
      ]);
    }
    const flyers = {ChunkType.flutterPass, ChunkType.jellyPass};
    pool.removeWhere(_recent.contains);
    if (_recent.reversed.take(2).any(flyers.contains)) {
      pool.removeWhere(flyers.contains);
    }
    final chosen = pool[_rng.nextInt(pool.length)];
    _recent.add(chosen);
    if (_recent.length > 6) _recent.removeAt(0);
    _chunkCount++;
    return chosen;
  }

  double _appendGround(double startX, double width) {
    if (segments.isNotEmpty) {
      final last = segments.last;
      if ((last.x + last.width - startX).abs() < 0.5) {
        last.width += width;
        return startX + width;
      }
    }
    segments.add(GroundSegment(startX, width));
    return startX + width;
  }

  ChunkType spawnNextChunk() {
    final chunk = _pickNextChunk();
    final speedScale = (game.scrollSpeed / RunnyGame.baseSpeed).clamp(1.0, RunnyGame.levelSpeedCap);
    var cursor = _rightmostEdge();
    final chunkStart = cursor;
    // A little breathing room of varying length between encounters.
    cursor = _appendGround(cursor, _rng.nextInt(5) * 14.0 * speedScale);

    switch (chunk) {
      case ChunkType.flutterPass:
      case ChunkType.jellyPass:
        // Keep the entire sweep on the opposite side of the coin path.
        final high = _rng.nextBool();
        final flutter = chunk == ChunkType.flutterPass;
        final width = 400 * speedScale;
        _appendGround(cursor, width);
        game.worldLayer.add(
          DroneEnemy(
            position: Vector2(cursor + width / 2 - 16, high ? 55 : 140),
            kind: flutter ? Flyer.flutter : Flyer.jelly,
            amplitude: (flutter ? 25 : 31) + _rng.nextDouble() * 5,
            frequency: flutter ? 2.45 : 1.65,
            phase: _rng.nextDouble() * pi * 2,
          ),
        );
        for (int i = 0; i < 5; i++) {
          final t = i / 4;
          final bend = sin(t * pi) * 18;
          game.worldLayer.add(
            CoinCollectible(
              position: Vector2(
                cursor + width * (.2 + .6 * t) - 10,
                high ? 137 + bend : 62 - bend,
              ),
            ),
          );
        }
        break;

      case ChunkType.skyRibbon:
      case ChunkType.coinWave:
        final ribbon = chunk == ChunkType.skyRibbon;
        final count = ribbon ? 8 : 6;
        final width = (ribbon ? 420 : 320) * sqrt(speedScale);
        _appendGround(cursor, width);
        final mid = ribbon ? 100.0 : 125 + _rng.nextDouble() * 32;
        final direction = _rng.nextBool() ? 1 : -1;
        final bend = 16 + _rng.nextDouble() * 16;
        for (var i = 0; i < count; i++) {
          final t = i / (count - 1);
          final dy = ribbon ? 54 * cos(t * pi) : bend * sin(t * 2 * pi);
          game.worldLayer.add(
            CoinCollectible(
              position: Vector2(
                cursor + 50 + t * (width - 120),
                mid + direction * dy,
              ),
            ),
          );
        }
        break;

      case ChunkType.riverArc:
        cursor = _appendGround(cursor, tileWidth * 3);
        final riverW = (76 * speedScale).roundToDouble();
        _spawnCoinArc(
          cursor + riverW * 0.5,
          RunnyGame.groundY - 62,
          5,
          spread: 24,
        );
        cursor += riverW;
        _appendGround(cursor, tileWidth * 4);
        break;

      case ChunkType.spikeHurdle:
        final entryW = tileWidth * 4 * speedScale;
        final exitW = tileWidth * 4;
        final spikeX = cursor + entryW;
        _appendGround(cursor, entryW + 32 + exitW);
        game.worldLayer.add(
          SpikeObstacle(position: Vector2(spikeX, RunnyGame.groundY - 24)),
        );
        _spawnCoinArc(spikeX + 16, RunnyGame.groundY - 72, 3, spread: 26);
        break;

      case ChunkType.robotBounce:
        final entryW = tileWidth * 4.5 * speedScale;
        final exitW = tileWidth * 4.5;
        final botX = cursor + entryW;
        _appendGround(cursor, entryW + 32 + exitW);
        game.worldLayer.add(
          RobotEnemy(position: Vector2(botX, RunnyGame.groundY - 32)),
        );
        _spawnCoinArc(botX - 10, RunnyGame.groundY - 84, 3, spread: 26);
        break;

      case ChunkType.doubleSpikes:
        final entryW = tileWidth * 3.5 * speedScale;
        final midW = tileWidth * 5 * speedScale;
        final exitW = tileWidth * 3.5;
        final spike1X = cursor + entryW;
        final spike2X = spike1X + 32 + midW;
        _appendGround(cursor, entryW + 32 + midW + 32 + exitW);
        game.worldLayer.add(
          SpikeObstacle(position: Vector2(spike1X, RunnyGame.groundY - 24)),
        );
        _spawnCoinArc(spike1X + 16, RunnyGame.groundY - 70, 3, spread: 24);
        game.worldLayer.add(
          SpikeObstacle(position: Vector2(spike2X, RunnyGame.groundY - 24)),
        );
        _spawnCoinArc(spike2X + 16, RunnyGame.groundY - 70, 3, spread: 24);
        break;

      case ChunkType.riverThenBot:
        cursor = _appendGround(cursor, tileWidth * 3);
        final riverW = (72 * speedScale).roundToDouble();
        _spawnCoinArc(
          cursor + riverW * 0.5,
          RunnyGame.groundY - 58,
          3,
          spread: 24,
        );
        cursor += riverW;
        final landingW = tileWidth * 5 * speedScale;
        final botX = cursor + landingW;
        _appendGround(cursor, landingW + 32 + tileWidth * 4);
        game.worldLayer.add(
          RobotEnemy(position: Vector2(botX, RunnyGame.groundY - 32)),
        );
        _spawnCoinArc(botX - 8, RunnyGame.groundY - 82, 3, spread: 24);
        break;

      case ChunkType.twinRivers:
        cursor = _appendGround(cursor, tileWidth * 3);
        final r1 = (68 * speedScale).roundToDouble();
        _spawnCoinArc(cursor + r1 * 0.5, RunnyGame.groundY - 58, 3, spread: 24);
        cursor += r1;
        final islandW = tileWidth * 4 * speedScale;
        _appendGround(cursor, islandW);
        game.worldLayer.add(
          CoinCollectible(
            position: Vector2(
              cursor + islandW * 0.5 - 10,
              RunnyGame.groundY - 32,
            ),
          ),
        );
        cursor += islandW;
        final r2 = (72 * speedScale).roundToDouble();
        _spawnCoinArc(cursor + r2 * 0.5, RunnyGame.groundY - 58, 3, spread: 24);
        cursor += r2;
        _appendGround(cursor, tileWidth * 4);
        break;

      case ChunkType.gauntlet:
        final entryW = tileWidth * 3.5 * speedScale;
        final midW = tileWidth * 5 * speedScale;
        final exitW = tileWidth * 4.5;
        final spikeX = cursor + entryW;
        final botX = spikeX + 32 + midW;
        _appendGround(cursor, entryW + 32 + midW + 32 + exitW);
        game.worldLayer.add(
          SpikeObstacle(position: Vector2(spikeX, RunnyGame.groundY - 24)),
        );
        _spawnCoinArc(spikeX + 16, RunnyGame.groundY - 70, 3, spread: 24);
        game.worldLayer.add(
          RobotEnemy(position: Vector2(botX, RunnyGame.groundY - 32)),
        );
        for (var i = 0; i < 3; i++) {
          game.worldLayer.add(
            CoinCollectible(
              position: Vector2(botX + 56 + i * 28, RunnyGame.groundY - 32),
            ),
          );
        }
        break;

      case ChunkType.springSkyTrail:
        cursor = _appendGround(cursor, tileWidth * 4);
        final springX = cursor - 44;
        game.worldLayer.add(
          SpringPad(position: Vector2(springX, RunnyGame.groundY - 24)),
        );
        final gapW = (96 * speedScale).roundToDouble();
        _spawnCoinArc(
          springX + gapW * 0.7,
          RunnyGame.groundY - 120,
          6,
          spread: 26,
        );
        cursor += gapW;
        _appendGround(cursor, tileWidth * 5);
        break;

      case ChunkType.dronePatrol:
        final entryW = tileWidth * 4 * speedScale;
        final exitW = tileWidth * 4.5;
        final droneX = cursor + entryW;
        _appendGround(cursor, entryW + 32 + exitW);
        game.worldLayer.add(
          DroneEnemy(position: Vector2(droneX, RunnyGame.groundY - 68)),
        );
        _spawnCoinArc(droneX - 10, RunnyGame.groundY - 110, 3, spread: 26);
        break;

      case ChunkType.elevatedPlatform:
        final entryW = tileWidth * 3.5 * speedScale;
        final midW = tileWidth * 5 * speedScale;
        final exitW = tileWidth * 4;
        final platX = cursor + entryW;
        _appendGround(cursor, entryW + midW + exitW);
        game.worldLayer.add(
          FloatingPlatform(
            position: Vector2(platX, RunnyGame.groundY - 64),
            width: 96,
          ),
        );
        game.worldLayer.add(
          SpikeObstacle(position: Vector2(platX + 12, RunnyGame.groundY - 24)),
        );
        game.worldLayer.add(
          SpikeObstacle(position: Vector2(platX + 56, RunnyGame.groundY - 24)),
        );
        for (var i = 0; i < 4; i++) {
          game.worldLayer.add(
            CoinCollectible(
              position: Vector2(platX + 6 + i * 24, RunnyGame.groundY - 94),
            ),
          );
        }
        break;

      case ChunkType.spikeDroneCombo:
        final entryW = tileWidth * 3.5 * speedScale;
        final spikeX = cursor + entryW;
        cursor = _appendGround(cursor, entryW + 32 + tileWidth * 2);
        game.worldLayer.add(
          SpikeObstacle(position: Vector2(spikeX, RunnyGame.groundY - 24)),
        );
        final riverW = (92 * speedScale).roundToDouble();
        game.worldLayer.add(
          DroneEnemy(
            position: Vector2(cursor + riverW * 0.45, RunnyGame.groundY - 64),
          ),
        );
        _spawnCoinArc(
          cursor + riverW * 0.5,
          RunnyGame.groundY - 104,
          3,
          spread: 24,
        );
        cursor += riverW;
        _appendGround(cursor, tileWidth * 4);
        break;

      case ChunkType.crumblingRiver:
        cursor = _appendGround(cursor, tileWidth * 3);
        final r1 = (54 * speedScale).roundToDouble();
        cursor += r1;
        final b1X = cursor;
        game.worldLayer.add(
          CrumblingBridge(position: Vector2(b1X, RunnyGame.groundY), width: 48),
        );
        game.worldLayer.add(
          CoinCollectible(position: Vector2(b1X + 14, RunnyGame.groundY - 32)),
        );
        cursor += 48 + (54 * speedScale).roundToDouble();
        final b2X = cursor;
        game.worldLayer.add(
          CrumblingBridge(position: Vector2(b2X, RunnyGame.groundY), width: 48),
        );
        game.worldLayer.add(
          CoinCollectible(position: Vector2(b2X + 14, RunnyGame.groundY - 32)),
        );
        cursor += 48 + (54 * speedScale).roundToDouble();
        _appendGround(cursor, tileWidth * 4);
        break;

      case ChunkType.chargerAmbush:
        final entryW = tileWidth * 5 * speedScale;
        final exitW = tileWidth * 4;
        final botX = cursor + entryW;
        _appendGround(cursor, entryW + 32 + exitW);
        game.worldLayer.add(
          ChargerEnemy(position: Vector2(botX, RunnyGame.groundY - 22)),
        );
        _spawnCoinArc(botX - 24, RunnyGame.groundY - 76, 4, spread: 24);
        break;
    }

    if (_chunkCount > 1 && _chunkCount % 4 == 0) {
      final kind = PowerUpKind.values[_rng.nextInt(PowerUpKind.values.length)];
      game.worldLayer.add(
        PowerUpCollectible(
          kind: kind,
          position: Vector2(chunkStart + 52, RunnyGame.groundY - 68),
        ),
      );
    }
    return chunk;
  }

  void _spawnCoinArc(
    double centerX,
    double peakY,
    int count, {
    double spread = 26,
  }) {
    peakY -= _rng.nextInt(4) * 9;
    final startX = centerX - ((count - 1) * spread) / 2;
    for (var i = 0; i < count; i++) {
      final norm = (i - (count - 1) / 2) / max(1, (count - 1) / 2);
      final y = peakY + norm * norm * 16;
      game.worldLayer.add(
        CoinCollectible(position: Vector2(startX + i * spread, y)),
      );
    }
  }

  @override
  void render(Canvas canvas) {
    final water = game.art.waterTile;
    for (var idx = 0; idx < segments.length - 1; idx++) {
      final left = segments[idx];
      final right = segments[idx + 1];
      final gapStart = left.x + left.width;
      final gapEnd = right.x;
      if (gapEnd <= gapStart || gapEnd < -8 || gapStart > game.worldWidth + 8) {
        continue;
      }
      var x = gapStart;
      while (x < gapEnd) {
        final w = min(tileWidth, gapEnd - x);
        water.render(
          canvas,
          position: Vector2(
            x.roundToDouble(),
            RunnyGame.groundY + riverTopOffset,
          ),
          size: Vector2(w.ceilToDouble(), riverHeight),
          overridePaint: _tilePaint,
        );
        x += tileWidth;
      }
    }

    final tile = game.art.groundTile;
    for (final seg in segments) {
      final count = (seg.width / tileWidth).ceil();
      for (var i = 0; i < count; i++) {
        final x = seg.x + i * tileWidth;
        if (x + tileWidth < -8 || x > game.worldWidth + 8) continue;
        final w = min(tileWidth, seg.x + seg.width - x);
        tile.render(
          canvas,
          position: Vector2(x.roundToDouble(), RunnyGame.groundY),
          size: Vector2(w.ceilToDouble(), tileHeight),
          overridePaint: _tilePaint,
        );
      }
    }
  }
}

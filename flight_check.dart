import 'dart:io';
import 'dart:ui' as ui;

import 'package:flutter/widgets.dart';
import 'package:flame/components.dart';
import 'package:runny/game/runny_game.dart';
import 'package:runny/game/components/obstacles.dart';
import 'package:runny/game/components/ground_manager.dart';
import 'package:runny/game/components/collectibles.dart';
import 'package:shared_preferences/shared_preferences.dart';

class Trial extends RunnyGame {
  double time = 0;
  @override
  double get runTime => time;
}

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  SharedPreferences.setMockInitialValues({});
  final g = Trial()..state = GameState.playing;
  final ground = g.ground..game = g;
  final seen = <ChunkType>{};
  for (int seed = 0; seed < 30; seed++) {
    ground.reset(seed);
    final recent = <ChunkType>[];
    for (int i = 0; i < 100; i++) {
      g.time = i.toDouble();
      g.scrollSpeed = 190 + i * 2;
      final chunk = ground.spawnNextChunk();
      if (recent.contains(chunk)) throw 'repeat $chunk';
      seen.add(chunk);
      recent.add(chunk);
      if (recent.length > 6) recent.removeAt(0);
      for (final f in g.worldLayer.children.whereType<DroneEnemy>()) {
        if (f.kind == Flyer.drone) continue;
        final lo = f.y - f.amplitude, hi = f.y + f.amplitude + 24;
        if (lo < 0 || hi > 216) throw 'offscreen';
        for (final c in g.worldLayer.children.whereType<CoinCollectible>()) {
          if (c.y + 20 > lo && c.y < hi) throw 'blocked coin';
        }
        f.game = g;
        for (int frame = 0; frame < 180; frame++) {
          f.update(1 / 60);
          if (f.y < lo - .001 || f.y + 24 > hi + .001) throw 'motion';
        }
      }
      g.worldLayer.removeAll(g.worldLayer.children.toList());
    }
  }
  if (seen.length != ChunkType.values.length) throw 'missing chunks';
  print('PASS 3000 sections, all types, spacing, flight and coins');
  await g.art.load();
  await g.daily.load();
  g.daily.upgrades['court'] = 4;
  g.worldWidth = 560;
  g.time = 0;
  g.player.game = g;
  g.player.reset();
  g.player.y = 139;
  g.parallax.game = g;
  g.parallax.ensureCoverage();
  ground.reset();
  final rec = ui.PictureRecorder();
  final c = Canvas(rec)..scale(2);
  g.parallax.render(c);
  ground.render(c);
  void draw(PositionComponent o) {
    c.save();
    c.translate(o.x, o.y);
    o.render(c);
    c.restore();
  }

  draw(g.player);
  for (final f in [Flyer.flutter, Flyer.jelly]) {
    draw(
      DroneEnemy(
        position: Vector2(
          f == Flyer.flutter ? 310 : 478,
          f == Flyer.flutter ? 60 : 135,
        ),
        kind: f,
      )..game = g,
    );
  }
  for (int i = 0; i < 5; i++) {
    draw(
      CoinCollectible(
        position: Vector2(238 + i * 36, 155 - (i - 2) * (i - 2) * 4.0),
      )..game = g,
    );
  }
  final img = await rec.endRecording().toImage(1120, 540);
  final data = await img.toByteData(format: ui.ImageByteFormat.png);
  File('../Sky-Garden.png').writeAsBytesSync(data!.buffer.asUint8List());
  exit(0);
}

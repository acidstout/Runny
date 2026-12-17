import 'package:flame/game.dart';
import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';

import 'game/runny_game.dart';
import 'ui/overlays.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  SystemChrome.setEnabledSystemUIMode(SystemUiMode.immersiveSticky);
  SystemChrome.setPreferredOrientations([
    DeviceOrientation.landscapeLeft,
    DeviceOrientation.landscapeRight,
  ]);
  runApp(const RunnyApp());
}

class RunnyApp extends StatelessWidget {
  const RunnyApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Runny',
      debugShowCheckedModeBanner: false,
      home: Scaffold(
        backgroundColor: Colors.black,
        body: GameWidget<RunnyGame>.controlled(
          gameFactory: RunnyGame.new,
          overlayBuilderMap: {
            'start': (_, game) => StartOverlay(game: game),
            'hud': (_, game) => HudOverlay(game: game),
            'pause': (_, game) => PauseOverlay(game: game),
            'gameOver': (_, game) => GameOverOverlay(game: game),
          },
        ),
      ),
    );
  }
}

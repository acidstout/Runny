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

class RunnyApp extends StatefulWidget {
  const RunnyApp({super.key});

  @override
  State<RunnyApp> createState() => _RunnyAppState();
}

class _RunnyAppState extends State<RunnyApp> {
  final _game = RunnyGame();

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Runny',
      debugShowCheckedModeBanner: false,
      // Gamepads drive the menus: A presses the focused button, the d-pad moves.
      shortcuts: {
        ...WidgetsApp.defaultShortcuts,
        const SingleActivator(LogicalKeyboardKey.gameButtonA): const ActivateIntent(),
      },
      home: Scaffold(
        backgroundColor: Colors.black,
        body: GameWidget<RunnyGame>(
          game: _game,
          focusNode: _game.focusNode,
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

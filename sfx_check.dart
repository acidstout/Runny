import 'dart:io';

import 'package:material_ui/material_ui.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:runny/game/runny_game.dart';
import 'package:runny/ui/overlays.dart';

void main() async {
  final b = WidgetsFlutterBinding.ensureInitialized();
  SharedPreferences.setMockInitialValues({});
  final prefs = await SharedPreferences.getInstance();
  final g = RunnyGame();
  final key = GlobalKey();
  FlutterError.onError = (error) {
    print(error);
    exit(1);
  };
  runApp(
    MaterialApp(
      home: Scaffold(
        body: PauseOverlay(key: key, game: g),
      ),
    ),
  );
  b.addPostFrameCallback((_) async {
    try {
      final sliders = <Slider>[];
      void find(Element el) {
        if (el.widget is Slider) sliders.add(el.widget as Slider);
        el.visitChildren(find);
      }

      key.currentContext!.visitChildElements(find);
      // Music first, then sound effects.
      if (sliders.length != 2) throw 'sliders';
      if (sliders[0].value != .30) throw 'default music volume';
      final slider = sliders[1];
      if (slider.value != .50) throw 'default volume';
      slider.onChanged!(.65);
      slider.onChangeEnd!(.65);
      await Future<void>.delayed(const Duration(milliseconds: 100));
      if (g.sfxVolume.value != .65 ||
          prefs.getDouble('runny_sfx_volume') != .65)
        throw 'volume not saved';
      await g.toggleSfx();
      if (g.sfxEnabledNotifier.value || g.sfxVolume.value != .65) throw 'mute';
      await g.toggleSfx();
      await g.saveSfxVolume(0);
      if (prefs.getDouble('runny_sfx_volume') != 0) throw 'zero';
      await g.saveSfxVolume(1);
      if (prefs.getDouble('runny_sfx_volume') != 1) throw 'maximum';
      print('PASS pause slider, save, mute, zero and maximum');
      exit(0);
    } catch (e) {
      print(e);
      exit(1);
    }
  });
}

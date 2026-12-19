import 'dart:io';

import 'package:flutter/widgets.dart';
import 'package:flame_audio/flame_audio.dart';

import 'lib/game/music.dart';

class FakePlayer implements AudioPlayer {
  bool playing = false, closed = false;
  final tracks = <String>[];
  ReleaseMode? loopMode;
  @override
  Future<void> setSource(Source s) async {
    tracks.add((s as AssetSource).path);
  }

  @override
  Future<void> setReleaseMode(ReleaseMode m) async {
    loopMode = m;
  }

  @override
  Future<void> setVolume(double v) async {}
  @override
  Future<void> setAudioContext(AudioContext c) async {}
  @override
  Future<void> resume() async {
    playing = true;
  }

  @override
  Future<void> pause() async {
    playing = false;
  }

  @override
  Future<void> release() async {
    playing = false;
  }

  @override
  Future<void> dispose() async {
    closed = true;
  }

  @override
  set audioCache(AudioCache cache) {}
  @override
  dynamic noSuchMethod(Invocation i) => super.noSuchMethod(i);
}

void main() async {
  WidgetsFlutterBinding.ensureInitialized();
  final p = FakePlayer();
  final music = GameMusic(create: () => p);
  try {
    await music.sync(true);
    if (!p.playing ||
        p.loopMode != ReleaseMode.loop ||
        p.tracks.single != 'pocket_parade.ogg')
      throw 'play';
    await music.sync(false);
    if (p.playing) throw 'pause';
    await music.sync(true);
    if (!p.playing || p.tracks.length != 1) throw 'resume';
    music.enabled.value = false;
    await music.sync(true);
    if (p.playing) throw 'off';
    music.enabled.value = true;
    music.volume.value = 0;
    await music.sync(true);
    if (p.playing) throw 'silent';
    music.volume.value = GameMusic.defaultVolume;
    await music.sync(true);
    if (!p.playing || p.tracks.length != 1) throw 'on again';
    await music.close();
    if (!p.closed) throw 'dispose';
    print('PASS music controls');
    exit(0);
  } catch (e) {
    print(e);
    exit(1);
  }
}

import 'package:flame_audio/flame_audio.dart';
import 'package:flutter/foundation.dart';

enum MusicChoice {
  fun('FUN', 'carriage.ogg'),
  soft('SOFT', 'stardust.ogg'),
  off('OFF', null);

  const MusicChoice(this.label, this.file);
  final String label;
  final String? file;
}

class GameMusic {
  final choice = ValueNotifier(MusicChoice.fun);
  final AudioPlayer Function() _create;
  GameMusic({AudioPlayer Function()? create})
    : _create = create ?? AudioPlayer.new;
  AudioPlayer? _player;
  MusicChoice? _loaded;
  Future<void> _queue = Future.value();
  bool _closed = false;
  bool _active = false;

  // Serialize changes so a slow load cannot start a second song after a mute.
  Future<void> sync(bool active) {
    _active = active;
    return _queue = _queue
        .then((_) async {
          if (_closed) return;
          final track = choice.value;
          if (!_active || track.file == null) {
            await _player?.pause();
            return;
          }
          final p = _player ??= _create();
          if (_loaded != track) {
            _loaded = null;
            await p.release();
            p.audioCache = FlameAudio.audioCache;
            await p.setAudioContext(
              AudioContextConfig(focus: AudioContextConfigFocus.mixWithOthers)
                  .build(),
            );
            await p.setReleaseMode(ReleaseMode.loop);
            await p.setVolume(0.38);
            await p.setSource(AssetSource(track.file!));
            _loaded = track;
          }
          if (!_closed && _active && choice.value == track) await p.resume();
        })
        .catchError((Object error) {
          debugPrint('Music unavailable: $error');
          _loaded = null;
        });
  }

  Future<void> close() async {
    _closed = true;
    await _queue;
    await _player?.dispose();
    choice.dispose();
  }
}

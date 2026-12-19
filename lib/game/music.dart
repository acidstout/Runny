import 'package:flame_audio/flame_audio.dart';
import 'package:flutter/foundation.dart';

/// The 8-bit loop "Pocket Parade" (assets/audio/pocket_parade.ogg, rendered by
/// tools/render_audio.bat from the same synthesizer as the Windows version).
class GameMusic {
  static const file = 'pocket_parade.ogg';
  static const defaultVolume = 0.30;

  final enabled = ValueNotifier(true);
  final volume = ValueNotifier(defaultVolume);
  final AudioPlayer Function() _create;
  GameMusic({AudioPlayer Function()? create})
    : _create = create ?? AudioPlayer.new;
  AudioPlayer? _player;
  bool _loaded = false;
  Future<void> _queue = Future.value();
  bool _closed = false;
  bool _active = false;

  bool get _audible => enabled.value && volume.value > 0;

  // Serialize changes so a slow load cannot start the song after a mute.
  Future<void> sync(bool active) {
    _active = active;
    return _queue = _queue
        .then((_) async {
          if (_closed) return;
          if (!_active || !_audible) {
            await _player?.pause();
            return;
          }
          final p = _player ??= _create();
          if (!_loaded) {
            p.audioCache = FlameAudio.audioCache;
            await p.setAudioContext(
              AudioContextConfig(focus: AudioContextConfigFocus.mixWithOthers)
                  .build(),
            );
            await p.setReleaseMode(ReleaseMode.loop);
            await p.setSource(AssetSource(file));
            _loaded = true;
          }
          await p.setVolume(volume.value);
          if (!_closed && _active && _audible) await p.resume();
        })
        .catchError((Object error) {
          debugPrint('Music unavailable: $error');
          _loaded = false;
        });
  }

  /// Applies a volume change at once, without waiting for the queue.
  void applyVolume() {
    final p = _player;
    if (p != null && _loaded) p.setVolume(volume.value).catchError((_) {});
  }

  Future<void> close() async {
    _closed = true;
    await _queue;
    await _player?.dispose();
    enabled.dispose();
    volume.dispose();
  }
}

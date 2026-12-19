import 'dart:async';
import 'dart:math';

import 'package:flame/components.dart';
import 'package:flame/events.dart';
import 'package:flame/game.dart';
import 'package:flame_audio/flame_audio.dart';
import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'components/collectibles.dart';
import 'components/ground_manager.dart';
import 'components/parallax_bg.dart';
import 'components/player.dart';
import 'daily_system.dart';
import 'input_bindings.dart';
import 'pixel_art.dart';
import 'music.dart';

enum GameState { start, playing, paused, gameOver }

class RunnyGame extends FlameGame
    with HasCollisionDetection, KeyboardEvents {
  static const double worldHeight = 270;
  static const double groundY = 216;
  static const double baseSpeed = 190;
  /// Each level (sky change, every 25 s) runs 15% faster, up to level 11.
  static const double levelSpeedStep = 1.15;
  static const double levelSpeedCap = 4.05;
  static const double dashTime = 6.0;
  static const double dashSpeedFactor = 1.45;
  static const String _bestScoreKey = 'runny_best_score';
  static const String _skinIndexKey = 'runny_skin_index';
  static const _sfxVolumeKey = 'runny_sfx_volume';
  static const defaultSfxVolume = 0.50;
  static const _musicVolumeKey = 'runny_music_volume';
  static const _musicEnabledKey = 'runny_music_enabled';
  static const _princessModeKey = 'runny_princess_mode';
  static const String _sfxEnabledKey = 'runny_sfx_enabled';
  static const String _winterThemeKey = 'runny_winter_theme';

  double worldWidth = 480;

  final PixelArtBank art = PixelArtBank();
  final DailySystem daily = DailySystem();
  final ParallaxBg parallax = ParallaxBg();
  final GroundManager ground = GroundManager();
  final Player player = Player();
  final Component worldLayer = Component();

  final ValueNotifier<int> scoreNotifier = ValueNotifier<int>(0);
  final ValueNotifier<int> coinsNotifier = ValueNotifier<int>(0);
  final ValueNotifier<int> bestScoreNotifier = ValueNotifier<int>(0);
  final ValueNotifier<int> skinIndexNotifier = ValueNotifier<int>(0);
  final ValueNotifier<int> comboNotifier = ValueNotifier<int>(1);
  final ValueNotifier<double> comboProgressNotifier = ValueNotifier<double>(0);
  final ValueNotifier<bool> feverNotifier = ValueNotifier<bool>(false);
  final ValueNotifier<String> bannerNotifier = ValueNotifier<String>('');
  final ValueNotifier<String> powerUpLabelNotifier = ValueNotifier<String>('');
  final sfxVolume = ValueNotifier<double>(defaultSfxVolume);
  final ValueNotifier<bool> sfxEnabledNotifier = ValueNotifier<bool>(true);
  final ValueNotifier<bool> winterThemeNotifier = ValueNotifier<bool>(true);
  /// Classic mode (the runner) or princess mode (carriage, horse, guard).
  final princessMode = ValueNotifier<bool>(false);
  final input = InputBindings();
  /// The game's own keyboard focus; menus hand it back when a run starts.
  final focusNode = FocusNode(debugLabel: 'game');
  /// Set by the start menu while one of its panels is open.
  bool menuPanelOpen = false;

  GameState state = GameState.start;
  double scrollSpeed = baseSpeed;
  int stompsThisRun = 0;
  int lastBonusCoins = 0;
  int maxComboThisRun = 1;
  List<String> newMilestones = [];

  double _distanceScore = 0;
  double _runTime = 0;
  double _cruise = baseSpeed;
  double _shakeTime = 0;
  double _shakeIntensity = 0;
  double _hitStopTimer = 0;
  double _comboTimer = 0;
  double _feverTimer = 0;
  double _bannerTimer = 0;
  int _comboHits = 0;
  SkyPhase _lastSkyPhase = SkyPhase.day;
  bool _audioReady = false;
  final music = GameMusic();
  bool _foreground = true;
  bool _musicReady = false;
  bool _disposed = false;

  void _syncMusic() {
    if (_musicReady && !_disposed) {
      unawaited(music.sync(_foreground && state != GameState.paused));
    }
  }

  @override
  void lifecycleStateChange(AppLifecycleState state) {
    super.lifecycleStateChange(state);
    _foreground = state == AppLifecycleState.resumed;
    _syncMusic();
  }

  Future<void> toggleMusic() async {
    music.enabled.value = !music.enabled.value;
    _syncMusic();
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setBool(_musicEnabledKey, music.enabled.value);
    } catch (_) {}
  }

  void setMusicVolume(double value) {
    music.volume.value = value.clamp(0.0, 1.0);
    music.applyVolume();
    _syncMusic();
  }

  Future<void> saveMusicVolume(double value) async {
    setMusicVolume(value);
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setDouble(_musicVolumeKey, music.volume.value);
    } catch (_) {}
  }

  final Map<String, List<AudioPlayer>> _sfxPools = {};
  final Map<String, int> _sfxCursor = {};
  final Random _rng = Random();

  RunnyGame();

  double get runTime => _runTime;

  bool get isFever => _feverTimer > 0;

  HeroSkin skinAt(int i) {
    final skin = heroSkins[i % heroSkins.length];
    return princessMode.value ? skin : skin.asClassic();
  }

  HeroSkin get currentSkin => skinAt(skinIndexNotifier.value);

  bool get princessOwned => daily.isSkinUnlocked(princessId);

  /// Buys princess mode once (and switches to it), or toggles the mode once owned.
  Future<bool> togglePrincessMode() async {
    final buying = !princessOwned;
    if (buying) {
      if (!await daily.unlockSkin(princessId, princessCost)) return false;
      playSfx('powerup.wav');
    }
    princessMode.value = buying || !princessMode.value;
    await art.loadHeroSkin(currentSkin);
    player.restoreEscort();
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setBool(_princessModeKey, princessMode.value);
    } catch (_) {}
    return true;
  }

  /// Level 1 for the first 25 s, then one more per sky change.
  int get level => 1 + _runTime ~/ 25;

  SkyPhase get skyPhase {
    final cycle = (_runTime ~/ 25) % 3;
    return SkyPhase.values[cycle];
  }

  double get levelSpeed =>
      baseSpeed * min(pow(levelSpeedStep, level - 1).toDouble(), levelSpeedCap);

  @override
  void onGameResize(Vector2 size) {
    super.onGameResize(size);
    if (size.x <= 0 || size.y <= 0) return;
    worldWidth = (size.x / size.y) * worldHeight;
    camera.viewfinder.anchor = Anchor.topLeft;
    camera.viewfinder.position = Vector2.zero();
    camera.viewfinder.zoom = size.y / worldHeight;
    if (parallax.parent != null) {
      parallax.ensureCoverage();
    }
    if (player.parent != null) {
      player.updateHorizontalAnchor();
    }
  }

  double get activeScrollSpeed {
    if (state == GameState.start) return baseSpeed * 0.45;
    if (state == GameState.playing) return scrollSpeed;
    return 0;
  }

  @override
  Color backgroundColor() =>
      winterThemeNotifier.value ? GamePalette.winterSky : GamePalette.sky;

  @override
  Future<void> onLoad() async {
    await _loadPrefs();
    await daily.load();
    await input.load();
    HardwareKeyboard.instance.addHandler(input.observe);
    if (!princessOwned) princessMode.value = false;
    if (!daily.isSkinUnlocked(currentSkin.id)) {
      skinIndexNotifier.value = 0;
    }
    await art.load(currentSkin);
    await _preloadAudio();
    _musicReady = true;
    _syncMusic();

    await world.addAll([parallax, ground, worldLayer, player]);
    ground.reset();
    overlays.add('start');
  }

  Future<void> _preloadAudio() async {
    const poolSizes = <String, int>{
      'coin.wav': 2,
      'jump.wav': 1,
      'double_jump.wav': 1,
      'stomp.wav': 1,
      'spring.wav': 1,
      'powerup.wav': 1,
      'shield_break.wav': 1,
      'game_over.wav': 1,
      'slam.wav': 1,
      'fever.wav': 1,
    };
    try {
      await FlameAudio.audioCache.loadAll(poolSizes.keys.toList());
      for (final entry in poolSizes.entries) {
        final players = <AudioPlayer>[];
        _sfxPools[entry.key] = players;
        for (var i = 0; i < entry.value; i++) {
          if (_disposed) {
            _disposeAudioPools();
            return;
          }
          final p = AudioPlayer();
          players.add(p);
          p.audioCache = FlameAudio.audioCache;
          await p.setReleaseMode(ReleaseMode.stop);
          await p.setVolume(sfxVolume.value);
          await p.setSource(AssetSource(entry.key));
        }
      }
      if (_disposed) {
        _disposeAudioPools();
        return;
      }
      _audioReady = true;
    } catch (_) {
      _disposeAudioPools();
    }
  }

  bool get _canPlaySfx =>
      _audioReady && !_disposed && sfxEnabledNotifier.value && sfxVolume.value > 0;

  Future<void> saveSfxVolume(double value) async {
    sfxVolume.value = value.clamp(0.0, 1.0);
    if (sfxVolume.value == 0) {
      stopAllSfx();
    } else {
      playSfx('coin.wav');
    }
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setDouble(_sfxVolumeKey, sfxVolume.value);
    } catch (_) {}
  }

  void playSfx(String file) {
    if (!_canPlaySfx) return;
    final pool = _sfxPools[file];
    if (pool == null || pool.isEmpty) return;
    final idx = _sfxCursor[file] ?? 0;
    _sfxCursor[file] = (idx + 1) % pool.length;
    final player = pool[idx];
    unawaited(
      player.stop().then((_) async {
        if (!_canPlaySfx) return;
        if (player.volume != sfxVolume.value) {
          await player.setVolume(sfxVolume.value);
        }
        if (_canPlaySfx) {
          return player.resume();
        }
      }).catchError((_) {}),
    );
  }

  void stopAllSfx() {
    for (final pool in _sfxPools.values) {
      for (final p in pool) {
        unawaited(p.stop().catchError((_) {}));
      }
    }
  }

  void _disposeAudioPools() {
    _audioReady = false;
    for (final pool in _sfxPools.values) {
      for (final p in pool) {
        unawaited(p.dispose().catchError((_) {}));
      }
    }
    _sfxPools.clear();
    _sfxCursor.clear();
    try {
      FlameAudio.audioCache.clearAll();
    } catch (_) {}
  }

  @override
  void onRemove() {
    _disposed = true;
    unawaited(music.close());
    HardwareKeyboard.instance.removeHandler(input.observe);
    _disposeAudioPools();
    super.onRemove();
  }

  Future<void> toggleSfx() async {
    sfxEnabledNotifier.value = !sfxEnabledNotifier.value;
    if (!sfxEnabledNotifier.value) {
      stopAllSfx();
    }
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setBool(_sfxEnabledKey, sfxEnabledNotifier.value);
    } catch (_) {}
  }

  Future<void> toggleWinterTheme() async {
    winterThemeNotifier.value = !winterThemeNotifier.value;
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setBool(_winterThemeKey, winterThemeNotifier.value);
    } catch (_) {}
  }

  Future<void> _loadPrefs() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      bestScoreNotifier.value = prefs.getInt(_bestScoreKey) ?? 0;
      final savedSkin = prefs.getInt(_skinIndexKey) ?? 0;
      skinIndexNotifier.value = savedSkin.clamp(0, heroSkins.length - 1);
      // 1.2.0 stored a track choice; "off" carries over as music off.
      music.enabled.value =
          prefs.getBool(_musicEnabledKey) ?? prefs.getString('runny_music') != 'off';
      music.volume.value =
          (prefs.getDouble(_musicVolumeKey) ?? GameMusic.defaultVolume).clamp(0.0, 1.0);
      princessMode.value = prefs.getBool(_princessModeKey) ?? false;
      sfxVolume.value = (prefs.getDouble(_sfxVolumeKey) ?? defaultSfxVolume)
          .clamp(0.0, 1.0);
      sfxEnabledNotifier.value = prefs.getBool(_sfxEnabledKey) ?? true;
      winterThemeNotifier.value = prefs.getBool(_winterThemeKey) ?? true;
    } catch (_) {}
  }

  Future<void> _saveBestScore(int value) async {
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setInt(_bestScoreKey, value);
    } catch (_) {}
  }

  Future<void> selectSkin(int index) async {
    final normalized = ((index % heroSkins.length) + heroSkins.length) % heroSkins.length;
    final skin = skinAt(normalized);
    if (!daily.isSkinUnlocked(skin.id)) return;
    skinIndexNotifier.value = normalized;
    await art.loadHeroSkin(skin);
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setInt(_skinIndexKey, normalized);
    } catch (_) {}
  }

  Future<bool> unlockSkinAt(int index) async {
    final normalized = ((index % heroSkins.length) + heroSkins.length) % heroSkins.length;
    final skin = skinAt(normalized);
    final ok = await daily.unlockSkin(skin.id, skin.cost);
    if (ok) {
      skinIndexNotifier.value = normalized;
      await art.loadHeroSkin(skin);
      playSfx('powerup.wav');
      try {
        final prefs = await SharedPreferences.getInstance();
        await prefs.setInt(_skinIndexKey, normalized);
      } catch (_) {}
    }
    return ok;
  }

  void startGame() {
    if (!daily.isSkinUnlocked(currentSkin.id)) {
      skinIndexNotifier.value = 0;
      art.loadHeroSkin(currentSkin);
    }
    for (final child in worldLayer.children.toList()) {
      child.removeFromParent();
    }
    ground.reset();
    player.reset();
    scrollSpeed = baseSpeed;
    _cruise = baseSpeed;
    stompsThisRun = 0;
    lastBonusCoins = 0;
    maxComboThisRun = 1;
    newMilestones = [];
    _distanceScore = 0;
    _runTime = 0;
    _hitStopTimer = 0;
    _comboTimer = 0;
    _feverTimer = 0;
    _bannerTimer = 0;
    _comboHits = 0;
    _lastSkyPhase = SkyPhase.day;
    comboNotifier.value = 1;
    comboProgressNotifier.value = 0;
    feverNotifier.value = false;
    bannerNotifier.value = '';
    powerUpLabelNotifier.value = '';
    scoreNotifier.value = 0;
    coinsNotifier.value = 0;
    _shakeTime = 0;
    camera.viewfinder.position = Vector2.zero();

    if (daily.startWithShield) {
      player.hasShield = true;
      syncPowerUpHud();
    }

    state = GameState.playing;
    _syncMusic();
    focusNode.requestFocus();
    overlays.remove('start');
    overlays.remove('pause');
    overlays.remove('gameOver');
    overlays.add('hud');
  }

  void pauseGame() {
    if (state != GameState.playing) return;
    state = GameState.paused;
    _syncMusic();
    overlays.remove('hud');
    overlays.add('pause');
  }

  void resumeGame() {
    if (state != GameState.paused) return;
    state = GameState.playing;
    _syncMusic();
    focusNode.requestFocus();
    overlays.remove('pause');
    overlays.add('hud');
  }

  void returnToMenu() {
    state = GameState.start;
    _syncMusic();
    _runTime = 0;
    _feverTimer = 0;
    _bannerTimer = 0;
    feverNotifier.value = false;
    bannerNotifier.value = '';
    stopAllSfx();
    for (final child in worldLayer.children.toList()) {
      child.removeFromParent();
    }
    ground.reset();
    player.reset();
    overlays.remove('pause');
    overlays.remove('gameOver');
    overlays.remove('hud');
    overlays.add('start');
  }

  void _showBanner(String text) {
    bannerNotifier.value = text;
    _bannerTimer = 2.0;
  }

  void _bumpCombo() {
    _comboHits += 1;
    _comboTimer = 2.4;
    comboProgressNotifier.value = 1.0;
    final nextCombo = (1 + _comboHits ~/ 4).clamp(1, 4);
    if (nextCombo > maxComboThisRun) {
      maxComboThisRun = nextCombo;
    }
    if (nextCombo == 4 && comboNotifier.value < 4 && !isFever) {
      _feverTimer = daily.feverDuration;
      feverNotifier.value = true;
      _showBanner('FEVER MODE!');
      playSfx('fever.wav');
    }
    comboNotifier.value = nextCombo;
  }

  void collectCoin(double wx, double wy) {
    _bumpCombo();
    final coinMult = isFever ? 2 : 1;
    final pts = 10 * comboNotifier.value * coinMult;
    coinsNotifier.value += coinMult;
    scoreNotifier.value += pts;
    playSfx('coin.wav');
    worldLayer.add(
      FloatingText(
        text: isFever
            ? '+$pts FEVER!'
            : comboNotifier.value > 1
                ? '+$pts x${comboNotifier.value}'
                : '+$pts',
        position: Vector2(wx, wy - 6),
        color: isFever ? GamePalette.accentCyan : GamePalette.goldBright,
      ),
    );
  }

  void defeatRobot(double wx, double wy, {int baseBonus = 50}) {
    stompsThisRun += 1;
    _bumpCombo();
    final chainMult = pow(2, (player.airStompChain - 1).clamp(0, 2)).toInt();
    final pts = baseBonus * comboNotifier.value * chainMult;
    scoreNotifier.value += pts;
    _hitStopTimer = 0.04;
    _triggerShake(0.14, 3.0);
    playSfx('stomp.wav');
    worldLayer.add(
      FloatingText(
        text: player.airStompChain > 1 ? '+$pts CHAIN x$chainMult!' : '+$pts!',
        position: Vector2(wx, wy - 8),
        color: GamePalette.accentCyan,
      ),
    );
  }

  void triggerNearMiss(double wx, double wy) {
    _bumpCombo();
    scoreNotifier.value += 25;
    worldLayer.add(
      FloatingText(
        text: 'CLOSE! +25',
        position: Vector2(wx, wy - 10),
        color: GamePalette.grassBright,
      ),
    );
  }

  void activatePowerUp(PowerUpKind kind, double wx, double wy) {
    if (kind == PowerUpKind.shield) {
      player.hasShield = true;
      worldLayer.add(
        FloatingText(
          text: 'SHIELD!',
          position: Vector2(wx, wy - 8),
          color: GamePalette.accentCyan,
        ),
      );
    } else if (kind == PowerUpKind.magnet) {
      player.magnetTimer = daily.magnetDuration;
      worldLayer.add(
        FloatingText(
          text: 'MAGNET!',
          position: Vector2(wx, wy - 8),
          color: GamePalette.accentRed,
        ),
      );
    } else {
      player.dashTimer = dashTime;
      _showBanner('ROCKET DASH!');
      worldLayer.add(
        FloatingText(
          text: 'DASH!',
          position: Vector2(wx, wy - 8),
          color: GamePalette.goldBright,
        ),
      );
    }
    syncPowerUpHud();
    playSfx('powerup.wav');
  }

  void syncPowerUpHud() {
    final labels = <String>[];
    if (player.hasShield) labels.add('SHIELD');
    if (player.magnetTimer > 0) labels.add('MAGNET');
    if (player.dashTimer > 0) labels.add('DASH');
    powerUpLabelNotifier.value = labels.join(' + ');
  }

  Future<void> bankAndMenu() async {
    if (state != GameState.paused) return;
    state = GameState.gameOver;
    overlays.remove('pause');
    await _bankRun();
    returnToMenu();
  }

  Future<void> triggerGameOver() async {
    if (state == GameState.gameOver) return;
    state = GameState.gameOver;
    stopAllSfx();
    _triggerShake(0.24, 5.0);
    playSfx('game_over.wav');
    await _bankRun();
    overlays.remove('hud');
    overlays.remove('pause');
    overlays.add('gameOver');
  }

  Future<void> _bankRun() async {
    if (scoreNotifier.value > bestScoreNotifier.value) {
      bestScoreNotifier.value = scoreNotifier.value;
      _saveBestScore(bestScoreNotifier.value);
    }
    final result = await daily.recordRunStats(
      coins: coinsNotifier.value,
      stomps: stompsThisRun,
      score: scoreNotifier.value,
      maxCombo: maxComboThisRun,
    );
    lastBonusCoins = result.bonusCoins;
    newMilestones = result.newMilestones;
  }

  void _triggerShake(double duration, double intensity) {
    _shakeTime = duration;
    _shakeIntensity = intensity;
  }

  @override
  void update(double dt) {
    if (state == GameState.paused) return;

    if (_hitStopTimer > 0) {
      _hitStopTimer -= dt;
      return;
    }

    super.update(dt);

    if (_shakeTime > 0) {
      _shakeTime -= dt;
      if (_shakeTime <= 0) {
        camera.viewfinder.position = Vector2.zero();
      } else {
        camera.viewfinder.position = Vector2(
          (_rng.nextDouble() * 2 - 1) * _shakeIntensity,
          (_rng.nextDouble() * 2 - 1) * _shakeIntensity,
        );
      }
    }

    if (state != GameState.playing) return;

    if (_comboTimer > 0) {
      _comboTimer -= dt;
      comboProgressNotifier.value = (_comboTimer / 2.4).clamp(0.0, 1.0);
      if (_comboTimer <= 0) {
        _comboHits = 0;
        comboNotifier.value = 1;
        comboProgressNotifier.value = 0;
      }
    }

    if (_feverTimer > 0) {
      _feverTimer -= dt;
      if (_feverTimer <= 0) {
        _feverTimer = 0;
        feverNotifier.value = false;
      }
    }

    if (_bannerTimer > 0) {
      _bannerTimer -= dt;
      if (_bannerTimer <= 0) {
        bannerNotifier.value = '';
      }
    }

    _runTime += dt;
    final currentPhase = skyPhase;
    if (currentPhase != _lastSkyPhase) {
      _lastSkyPhase = currentPhase;
      final sky = switch (currentPhase) {
        SkyPhase.day => 'DAYBREAK!',
        SkyPhase.sunset => 'SUNSET!',
        SkyPhase.night => 'NIGHTFALL!',
      };
      _showBanner('$sky LEVEL $level');
    }

    // Ease into the faster level over about a second.
    final target = levelSpeed;
    _cruise = min(target, _cruise + target * 0.15 * dt);
    scrollSpeed = player.dashTimer > 0 ? _cruise * dashSpeedFactor : _cruise;
    _distanceScore += (scrollSpeed / baseSpeed) * 12 * dt;
    if (_distanceScore >= 1) {
      final whole = _distanceScore.floor();
      _distanceScore -= whole;
      scoreNotifier.value += whole;
    }
  }

  /// Keys that reach the game (no menu button took them). Menus get Enter, the
  /// gamepad's A and the arrows first through Flutter's focus system.
  @override
  KeyEventResult onKeyEvent(
    KeyEvent event,
    Set<LogicalKeyboardKey> keysPressed,
  ) {
    if (event is! KeyDownEvent) return KeyEventResult.ignored;
    final key = event.logicalKey;
    final back = key == LogicalKeyboardKey.escape || key == LogicalKeyboardKey.goBack;
    final action = input.actionFor(key);
    switch (state) {
      case GameState.playing:
        if (back || action == InputAction.pause) {
          pauseGame();
        } else if (action == InputAction.jump) {
          player.requestJump();
        } else if (action == InputAction.slam) {
          player.fastFall();
        } else {
          return KeyEventResult.ignored;
        }
        return KeyEventResult.handled;
      case GameState.paused:
        if (back || action == InputAction.pause) {
          resumeGame();
          return KeyEventResult.handled;
        }
      case GameState.start:
      case GameState.gameOver:
        if (action == InputAction.jump && !menuPanelOpen) {
          startGame();
          return KeyEventResult.handled;
        }
    }
    return KeyEventResult.ignored;
  }
}

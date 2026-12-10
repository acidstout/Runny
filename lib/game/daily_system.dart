import 'dart:math';

import 'package:material_ui/material_ui.dart';
import 'package:shared_preferences/shared_preferences.dart';

enum DailyMissionType { collectCoins, stompEnemies, reachScore }

class DailyMission {
  final DailyMissionType type;
  final String label;
  final int target;
  final int reward;
  int progress;
  bool rewarded;

  DailyMission({
    required this.type,
    required this.label,
    required this.target,
    required this.reward,
    this.progress = 0,
    this.rewarded = false,
  });

  bool get isCompleted => progress >= target;
}

class DailySystem {
  static const _bankKey = 'runny_banked_coins';
  static const _skinsKey = 'runny_unlocked_skins';
  static const _dateKey = 'runny_daily_date';

  final ValueNotifier<int> bankedCoins = ValueNotifier<int>(0);
  final ValueNotifier<int> missionVersion = ValueNotifier<int>(0);

  final Set<String> unlockedSkins = {'mint'};
  List<DailyMission> missions = [];
  String _todayKey = '';

  static String dateKeyFor(DateTime dt) {
    final m = dt.month.toString().padLeft(2, '0');
    final d = dt.day.toString().padLeft(2, '0');
    return '${dt.year}-$m-$d';
  }

  static int seedFor(DateTime dt) => dt.year * 10000 + dt.month * 100 + dt.day;

  Future<void> load([DateTime? now]) async {
    final date = now ?? DateTime.now();
    final key = dateKeyFor(date);
    _todayKey = key;
    missions = _generateMissions(seedFor(date));

    try {
      final prefs = await SharedPreferences.getInstance();
      bankedCoins.value = prefs.getInt(_bankKey) ?? 0;
      final savedSkins = prefs.getStringList(_skinsKey);
      if (savedSkins != null && savedSkins.isNotEmpty) {
        unlockedSkins
          ..clear()
          ..addAll(savedSkins);
      }
      final savedDate = prefs.getString(_dateKey) ?? '';
      if (savedDate == key) {
        for (var i = 0; i < missions.length; i++) {
          missions[i].progress = prefs.getInt('runny_m_prog_$i') ?? 0;
          missions[i].rewarded = prefs.getBool('runny_m_rew_$i') ?? false;
        }
      } else {
        await _saveDailyReset(prefs);
      }
    } catch (_) {}
    missionVersion.value += 1;
  }

  List<DailyMission> _generateMissions(int seed) {
    final rng = Random(seed);
    final coinTarget = 25 + rng.nextInt(4) * 10;
    final stompTarget = 3 + rng.nextInt(4) * 2;
    final scoreTarget = 500 + rng.nextInt(5) * 200;
    return [
      DailyMission(
        type: DailyMissionType.collectCoins,
        label: 'COLLECT $coinTarget COINS',
        target: coinTarget,
        reward: 20,
      ),
      DailyMission(
        type: DailyMissionType.stompEnemies,
        label: 'STOMP $stompTarget BOTS',
        target: stompTarget,
        reward: 25,
      ),
      DailyMission(
        type: DailyMissionType.reachScore,
        label: 'SCORE $scoreTarget',
        target: scoreTarget,
        reward: 30,
      ),
    ];
  }

  bool isSkinUnlocked(String id) => unlockedSkins.contains(id);

  Future<bool> unlockSkin(String id, int cost) async {
    if (unlockedSkins.contains(id)) return true;
    if (bankedCoins.value < cost) return false;
    bankedCoins.value -= cost;
    unlockedSkins.add(id);
    await _persistBankAndSkins();
    return true;
  }

  Future<void> addCoins(int amount) async {
    if (amount <= 0) return;
    bankedCoins.value += amount;
    await _persistBankAndSkins();
  }

  Future<int> recordRunStats({
    required int coins,
    required int stomps,
    required int score,
  }) async {
    var bonusCoins = 0;
    for (final m in missions) {
      if (m.type == DailyMissionType.collectCoins) {
        m.progress = min(m.target, m.progress + coins);
      } else if (m.type == DailyMissionType.stompEnemies) {
        m.progress = min(m.target, m.progress + stomps);
      } else if (m.type == DailyMissionType.reachScore) {
        m.progress = max(m.progress, min(m.target, score));
      }
      if (m.isCompleted && !m.rewarded) {
        m.rewarded = true;
        bonusCoins += m.reward;
      }
    }

    if (coins + bonusCoins > 0) {
      bankedCoins.value += coins + bonusCoins;
    }

    missionVersion.value += 1;
    await _persistAll();
    return bonusCoins;
  }

  Future<void> _persistBankAndSkins() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setInt(_bankKey, bankedCoins.value);
      await prefs.setStringList(_skinsKey, unlockedSkins.toList());
    } catch (_) {}
  }

  Future<void> _saveDailyReset(SharedPreferences prefs) async {
    await prefs.setString(_dateKey, _todayKey);
    for (var i = 0; i < missions.length; i++) {
      await prefs.setInt('runny_m_prog_$i', 0);
      await prefs.setBool('runny_m_rew_$i', false);
    }
  }

  Future<void> _persistAll() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      await prefs.setInt(_bankKey, bankedCoins.value);
      await prefs.setStringList(_skinsKey, unlockedSkins.toList());
      await prefs.setString(_dateKey, _todayKey);
      for (var i = 0; i < missions.length; i++) {
        await prefs.setInt('runny_m_prog_$i', missions[i].progress);
        await prefs.setBool('runny_m_rew_$i', missions[i].rewarded);
      }
    } catch (_) {}
  }
}

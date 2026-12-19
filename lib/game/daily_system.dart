import 'dart:math';

import 'package:material_ui/material_ui.dart';
import 'package:shared_preferences/shared_preferences.dart';

enum DailyMissionType { collectCoins, stompEnemies, reachScore }

class UpgradeSpec {
  final String id;
  final String name;
  final String desc;
  final List<int> costs;

  const UpgradeSpec({
    required this.id,
    required this.name,
    required this.desc,
    required this.costs,
  });

  int get maxLevel => costs.length;
}

const courtNames = ['HORSE & CARRIAGE', 'ROYAL GUARD', 'FULL ROYAL ESCORT'];
const courtHints = ['COLLECT COINS WITH YOUR HORSE', 'BLOCK HEAD-ON ATTACKS', 'HORSE COLLECTS • GUARD BLOCKS'];

/// Princess mode (carriage, princess, horse, guard) is bought once with banked coins.
const princessCost = 5000;
const princessId = 'princess';

const List<UpgradeSpec> upgradeSpecs = [
  UpgradeSpec(id: 'court', name: 'ROYAL ESCORT', desc: 'RESTORED EVERY RUN', costs: [5, 18]),
  UpgradeSpec(
    id: 'magnet',
    name: 'MAGNET BOOST',
    desc: '+1.5S DURATION / LV',
    costs: [30, 60, 100],
  ),
  UpgradeSpec(
    id: 'shield',
    name: 'START SHIELD',
    desc: 'SHIELD + LONGER I-FRAMES',
    costs: [40, 75, 120],
  ),
  UpgradeSpec(
    id: 'fever',
    name: 'FEVER EXTEND',
    desc: '+1.5S FEVER / LV',
    costs: [35, 70, 110],
  ),
];

class MilestoneSpec {
  final String id;
  final String label;
  final bool Function(DailySystem) check;

  const MilestoneSpec({
    required this.id,
    required this.label,
    required this.check,
  });
}

final List<MilestoneSpec> milestoneSpecs = [
  MilestoneSpec(
    id: 'runs_10',
    label: '10 RUNS',
    check: (d) => d.totalRuns >= 10,
  ),
  MilestoneSpec(
    id: 'stomps_25',
    label: '25 STOMPS',
    check: (d) => d.totalStomps >= 25,
  ),
  MilestoneSpec(
    id: 'stomps_100',
    label: '100 STOMPS',
    check: (d) => d.totalStomps >= 100,
  ),
  MilestoneSpec(
    id: 'coins_250',
    label: '250 COINS',
    check: (d) => d.totalCoins >= 250,
  ),
  MilestoneSpec(
    id: 'coins_1000',
    label: '1000 COINS',
    check: (d) => d.totalCoins >= 1000,
  ),
  MilestoneSpec(
    id: 'combo_4',
    label: 'FEVER x4',
    check: (d) => d.bestCombo >= 4,
  ),
];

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
  static const _runsKey = 'runny_stat_runs';
  static const _stompsKey = 'runny_stat_stomps';
  static const _coinsKey = 'runny_stat_coins';
  static const _comboKey = 'runny_stat_combo';

  final ValueNotifier<int> bankedCoins = ValueNotifier<int>(0);
  final ValueNotifier<int> missionVersion = ValueNotifier<int>(0);

  final Set<String> unlockedSkins = {'mint'};
  final Map<String, int> upgrades = {'magnet': 0, 'shield': 0, 'fever': 0};
  int totalRuns = 0;
  int totalStomps = 0;
  int totalCoins = 0;
  int bestCombo = 1;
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
      for (final spec in upgradeSpecs) {
        upgrades[spec.id] = (prefs.getInt('runny_upg_${spec.id}') ?? 0).clamp(0, spec.maxLevel);
      }
      totalRuns = prefs.getInt(_runsKey) ?? 0;
      totalStomps = prefs.getInt(_stompsKey) ?? 0;
      totalCoins = prefs.getInt(_coinsKey) ?? 0;
      bestCombo = prefs.getInt(_comboKey) ?? 1;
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

  // Saves from 1.2.0 may hold more escort levels than the two that remain.
  int upgradeLevel(String id) {
    final spec = upgradeSpecs.where((s) => s.id == id).firstOrNull;
    return min(upgrades[id] ?? 0, spec?.maxLevel ?? 0);
  }

  double get magnetDuration => 6.0 + upgradeLevel('magnet') * 1.5;

  double get feverDuration => 5.0 + upgradeLevel('fever') * 1.5;

  bool get startWithShield => upgradeLevel('shield') >= 1;

  double get shieldInvulnDuration => 0.9 + max(0, upgradeLevel('shield') - 1) * 0.6;

  bool isMilestoneUnlocked(String id) {
    for (final m in milestoneSpecs) {
      if (m.id == id) return m.check(this);
    }
    return false;
  }

  Future<bool> buyUpgrade(String id) async {
    final spec = upgradeSpecs.firstWhere((s) => s.id == id);
    final lv = upgradeLevel(id);
    if (lv >= spec.maxLevel) return false;
    final cost = spec.costs[lv];
    if (bankedCoins.value < cost) return false;
    bankedCoins.value -= cost;
    upgrades[id] = lv + 1;
    missionVersion.value += 1;
    await _persistAll();
    return true;
  }

  Future<void> addCoins(int amount) async {
    if (amount <= 0) return;
    bankedCoins.value += amount;
    await _persistBankAndSkins();
  }

  Future<({int bonusCoins, List<String> newMilestones})> recordRunStats({
    required int coins,
    required int stomps,
    required int score,
    int maxCombo = 1,
  }) async {
    final beforeUnlocked = {
      for (final m in milestoneSpecs)
        if (m.check(this)) m.id,
    };

    totalRuns += 1;
    totalStomps += stomps;
    totalCoins += coins;
    bestCombo = max(bestCombo, maxCombo);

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

    final newMilestones = <String>[
      for (final m in milestoneSpecs)
        if (!beforeUnlocked.contains(m.id) && m.check(this)) m.label,
    ];

    missionVersion.value += 1;
    await _persistAll();
    return (bonusCoins: bonusCoins, newMilestones: newMilestones);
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
      await prefs.setInt(_runsKey, totalRuns);
      await prefs.setInt(_stompsKey, totalStomps);
      await prefs.setInt(_coinsKey, totalCoins);
      await prefs.setInt(_comboKey, bestCombo);
      for (final spec in upgradeSpecs) {
        await prefs.setInt('runny_upg_${spec.id}', upgradeLevel(spec.id));
      }
      for (var i = 0; i < missions.length; i++) {
        await prefs.setInt('runny_m_prog_$i', missions[i].progress);
        await prefs.setBool('runny_m_rew_$i', missions[i].rewarded);
      }
    } catch (_) {}
  }
}

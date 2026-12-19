import 'dart:ui' as ui;
import 'dart:math' as math;
import 'package:flame/components.dart';
import 'package:material_ui/material_ui.dart';

import 'royal.dart';

class GamePalette {
  static const sky = Color(0xFF1898FF);
  static const skyDeep = Color(0xFF0E6BD8);
  static const grassBright = Color(0xFF68E830);
  static const grassMid = Color(0xFF28B020);
  static const grassDark = Color(0xFF106818);
  static const dirtOrange = Color(0xFFD86818);
  static const dirtBrown = Color(0xFF883808);
  static const dirtDark = Color(0xFF582000);
  static const panelBg = Color(0xFF1A2444);
  static const accentCyan = Color(0xFF60E8FF);
  static const accentRed = Color(0xFFE83030);
  static const goldBright = Color(0xFFFFF040);
  static const goldMid = Color(0xFFF8B000);
  static const goldDark = Color(0xFFA85800);
  static const robotRed = Color(0xFFE02828);
  static const robotDark = Color(0xFF701018);
  static const steel = Color(0xFFB8C8D8);
  static const steelDark = Color(0xFF586878);
  static const white = Color(0xFFFFFFFF);
  static const black = Color(0xFF101018);
  static const cloudLight = Color(0xFFF8FCFF);
  static const cloudShadow = Color(0xFFA8D8FF);
  static const mtnLight = Color(0xFF3890D8);
  static const mtnDark = Color(0xFF205898);
  static const mtnCap = Color(0xFFD8F0FF);
  static const trunk = Color(0xFF984818);
  static const trunkDark = Color(0xFF602808);
  static const sunsetSky = Color(0xFFE86830);
  static const sunsetHorizon = Color(0xFFB83848);
  static const nightSky = Color(0xFF141840);
  static const nightHorizon = Color(0xFF282868);
  static const winterSky = Color(0xFF5FA8E8);
  static const winterHorizon = Color(0xFFD6EEFF);
  static const winterSunsetSky = Color(0xFF9868A8);
  static const winterSunsetHorizon = Color(0xFFE0C8E8);
  static const winterNightHorizon = Color(0xFF385088);
}

enum SkyPhase { day, sunset, night }

class HeroSkin {
  final String id;
  final String name;
  final Color body;
  final Color highlight;
  final Color shadow;
  final Color accent;
  final Color shoe;
  final int cost;

  const HeroSkin({
    required this.id,
    required this.name,
    required this.body,
    required this.highlight,
    required this.shadow,
    required this.accent,
    required this.shoe,
    this.cost = 0,
    this.classic = false,
  });

  /// The 16x16 runner of classic mode instead of the princess.
  final bool classic;

  // Keep the original save key so existing wardrobe purchases carry over.
  bool get sparkles => id == 'shadow' && !classic;
  List<String> get rows => classic
      ? _classicRun0
      : sparkles
      ? starlightRows
      : heroPreviewRows;

  /// The same outfit for the classic runner. The last one is SHADOW there, as before
  /// princess mode existed.
  HeroSkin asClassic() {
    final s = id == 'shadow' ? classicShadow : this;
    return HeroSkin(
      id: id,
      name: s.name,
      body: s.body,
      highlight: s.highlight,
      shadow: s.shadow,
      accent: s.accent,
      shoe: s.shoe,
      cost: cost,
      classic: true,
    );
  }

  Map<String, Color> toPalette() => {
        'K': GamePalette.black,
        'B': body,
        'L': highlight,
        'D': shadow,
        'A': accent,
        'S': shoe,
        'G': const Color(0xffffb92e),
        'Y': const Color(0xffffef8f),
        'F': const Color(0xffffd4ae),
        'H': const Color(0xff9f443d),
        'U': const Color(0xffffb268),
        'V': const Color(0xff6a3044),
        'E': const Color(0xff295b81),
        'I': const Color(0xff54e5ef),
        'R': const Color(0xffce3563),
        'J': const Color(0xffed996e),
        'T': const Color(0xfff68145),
        'P': const Color(0xfff28085),
        'W': GamePalette.white,
        if (sparkles) ...{
          'K': const Color(0xff493579), 'V': const Color(0xff8e498b),
          'H': const Color(0xffd776af), 'T': const Color(0xffffb1d6),
          'U': const Color(0xffffdfed), 'G': const Color(0xff67e8ff),
          'Y': const Color(0xfffff5ad), 'I': const Color(0xffe055bb),
          'M': const Color(0xff73eadd), 'Q': const Color(0xff8353bf),
        },
      };
}

const classicShadow = HeroSkin(
  id: 'shadow',
  name: 'SHADOW',
  body: Color(0xFF383C58),
  highlight: Color(0xFF7078A0),
  shadow: Color(0xFF181828),
  accent: Color(0xFFFF3040),
  shoe: Color(0xFFFFF040),
  classic: true,
);

const heroSkins = <HeroSkin>[
  HeroSkin(
    id: 'mint',
    name: 'MINT',
    body: Color(0xFF28D090),
    highlight: Color(0xFF88FFCC),
    shadow: Color(0xFF108058),
    accent: Color(0xFFFF4858),
    shoe: Color(0xFFFF8820),
  ),
  HeroSkin(
    id: 'ember',
    name: 'EMBER',
    body: Color(0xFFFF5828),
    highlight: Color(0xFFFFB060),
    shadow: Color(0xFFA82010),
    accent: Color(0xFFFFE830),
    shoe: Color(0xFF2070E8),
    cost: 150,
  ),
  HeroSkin(
    id: 'violet',
    name: 'VIOLET',
    body: Color(0xFF8840F8),
    highlight: Color(0xFFC898FF),
    shadow: Color(0xFF481898),
    accent: Color(0xFF40F0FF),
    shoe: Color(0xFFFF4090),
    cost: 350,
  ),
  HeroSkin(
    id: 'solar',
    name: 'SOLAR',
    body: Color(0xFFF8C018),
    highlight: Color(0xFFFFF880),
    shadow: Color(0xFFB07000),
    accent: Color(0xFFE02828),
    shoe: Color(0xFF1898FF),
    cost: 600,
  ),
  HeroSkin(
    id: 'neon',
    name: 'NEON',
    body: Color(0xFF18F0B8),
    highlight: Color(0xFFA0FFF0),
    shadow: Color(0xFF088878),
    accent: Color(0xFFFF20C8),
    shoe: Color(0xFFFFF040),
    cost: 1000,
  ),
  HeroSkin(
    id: 'frost',
    name: 'FROST',
    body: Color(0xFF58C8FF),
    highlight: Color(0xFFD8F8FF),
    shadow: Color(0xFF2070B8),
    accent: Color(0xFFFFFFFF),
    shoe: Color(0xFF1A2444),
    cost: 1500,
  ),
  HeroSkin(
    id: 'bubble',
    name: 'BUBBLE',
    body: Color(0xFFFF68B8),
    highlight: Color(0xFFFFC0E8),
    shadow: Color(0xFFB02068),
    accent: Color(0xFF60E8FF),
    shoe: Color(0xFFFFFFFF),
    cost: 2200,
  ),
  HeroSkin(
    id: 'shadow',
    name: 'STARLIGHT',
    body: Color(0xffbf9aff),
    highlight: Color(0xfff9dafa),
    shadow: Color(0xff8561df),
    accent: Color(0xffff6da9),
    shoe: Color(0xfffff3b1),
    cost: 3000,
  ),
];

Paint pixelPaint([Color? color]) {
  final p = Paint()
    ..isAntiAlias = false
    ..filterQuality = FilterQuality.none;
  if (color != null) {
    p.color = color;
  }
  return p;
}

Future<Sprite> bakePixelSprite(
  List<String> rows,
  Map<String, Color> palette,
) async {
  final height = rows.length;
  final width = rows.isEmpty ? 1 : rows[0].length;
  final recorder = ui.PictureRecorder();
  final canvas = Canvas(recorder);
  final paint = pixelPaint();

  for (var y = 0; y < height; y++) {
    final row = rows[y];
    for (var x = 0; x < row.length; x++) {
      final ch = row[x];
      final color = palette[ch];
      if (color != null) {
        paint.color = color;
        canvas.drawRect(
          Rect.fromLTWH(x.toDouble(), y.toDouble(), 1, 1),
          paint,
        );
      }
    }
  }

  final picture = recorder.endRecording();
  final image = await picture.toImage(width, height);
  return Sprite(image);
}

class PixelArtBank {
  final royal = RoyalArt();
  late List<Sprite> heroRun;
  late List<Sprite> heroFlip;
  late final List<Sprite> coinFrames;
  late final List<Sprite> robotFrames;
  late final List<Sprite> droneFrames;
  late final List<Sprite> flutterFrames;
  late final List<Sprite> jellyFrames;
  late final List<Sprite> chargerFrames;
  late final List<Sprite> springFrames;
  late final Sprite platformTile;
  late final Sprite bridgeTile;
  late final Sprite shieldItem;
  late final Sprite magnetItem;
  late final Sprite dashItem;
  late final Sprite spikes;
  late final Sprite groundTile;
  late final Sprite waterTile;
  late final Sprite cloud;
  late final Sprite mountain;
  late final Sprite palm;
  late final Sprite pine;

  Future<void> load([HeroSkin? initialSkin]) async {
    await royal.load();
    await loadHeroSkin(initialSkin ?? heroSkins.first);
    coinFrames = await Future.wait([
      bakePixelSprite(_coin0, _coinPalette),
      bakePixelSprite(_coin1, _coinPalette),
      bakePixelSprite(_coin2, _coinPalette),
      bakePixelSprite(_coin1, _coinPalette),
    ]);
    robotFrames = await Future.wait([
      bakePixelSprite(_robot0, _robotPalette),
      bakePixelSprite(_robot1, _robotPalette),
    ]);
    droneFrames = await Future.wait([
      bakePixelSprite(_drone0, _robotPalette),
      bakePixelSprite(_drone1, _robotPalette),
    ]);
    flutterFrames = await Future.wait([
      bakePixelSprite(_flutterUp, _flutterColors),
      bakePixelSprite(_flutterDown, _flutterColors),
    ]);
    jellyFrames = await Future.wait([
      bakePixelSprite(_jellyLong, _jellyColors),
      bakePixelSprite(_jellyShort, _jellyColors),
    ]);
    chargerFrames = await Future.wait([
      bakePixelSprite(_charger0, _chargerPalette),
      bakePixelSprite(_charger1, _chargerPalette),
    ]);
    platformTile = await bakePixelSprite(_platformTile, _groundPalette);
    bridgeTile = await bakePixelSprite(_bridgeTile, _bridgePalette);
    springFrames = await Future.wait([
      bakePixelSprite(_spring0, _springPalette),
      bakePixelSprite(_spring1, _springPalette),
    ]);
    shieldItem = await bakePixelSprite(_shieldItem, _powerPalette);
    magnetItem = await bakePixelSprite(_magnetItem, _powerPalette);
    dashItem = await bakePixelSprite(_dashItem, _powerPalette);
    spikes = await bakePixelSprite(_spikes, _spikesPalette);
    groundTile = await bakePixelSprite(_buildGroundTile(), _groundPalette);
    waterTile = await bakePixelSprite(_buildWaterTile(), _waterPalette);
    cloud = await bakePixelSprite(_cloud, _sceneryPalette);
    mountain = await bakePixelSprite(_mountain, _sceneryPalette);
    palm = await bakePixelSprite(_palm, _sceneryPalette);
    pine = await bakePixelSprite(_pine, _sceneryPalette);
  }

  Future<void> loadHeroSkin(HeroSkin skin) async {
    final palette = skin.toPalette();
    if (skin.classic) {
      heroRun = await Future.wait([
        for (final rows in [_classicRun0, _classicRun1, _classicRun2, _classicRun3])
          bakePixelSprite(rows, palette),
      ]);
      heroFlip = await Future.wait([
        for (final rows in [_classicFlip0, _classicFlip1, _classicFlip2, _classicFlip3])
          bakePixelSprite(rows, palette),
      ]);
      return;
    }
    final idle = await bakePixelSprite(skin.rows, palette);
    final stride = await bakePixelSprite([
      ...skin.rows.take(31),
      '........KKSSK......KSSKK........',
    ], palette);
    heroRun = [idle, stride, idle, stride];
    heroFlip = [idle];
  }
}

// The classic 16x16 runner (Runny before 1.2.0).
const _classicRun0 = [
  '.....KKKKKK.....',
  '....KLLLLLLK....',
  '...KLLBBBBBBK...',
  '..KAAAAAAAAAAK..',
  'KKAAKBBBBBBBBK..',
  '.KK.KBBBBWWKWWK.',
  '....KBBBBWKWKWK.',
  '....KBBBBWWKWWK.',
  '....KBBBBBBBBBK.',
  '...KDBBBBBBBBDK.',
  '...KDBBBBBBBBDK.',
  '....KDDDDDDDDK..',
  '....KBBK..KBBK..',
  '...KSSK....KSSK.',
  '..KWWWK....KWWWK',
  '..KKKKK....KKKKK',
];

const _classicRun1 = [
  '................',
  '.....KKKKKK.....',
  '....KLLLLLLK....',
  '...KLLBBBBBBK...',
  '.KKAAAAAAAAAAK..',
  'KAA.KBBBBBBBBK..',
  '....KBBBBWWKWWK.',
  '....KBBBBWKWKWK.',
  '....KBBBBWWKWWK.',
  '....KBBBBBBBBBK.',
  '...KDBBBBBBBBDK.',
  '...KDBBBBBBBBDK.',
  '....KDDDDDDDDK..',
  '.....KBBKKBBK...',
  '....KSSKKSSK....',
  '....KKKKKKKK....',
];

const _classicRun2 = [
  '.....KKKKKK.....',
  '....KLLLLLLK....',
  '...KLLBBBBBBK...',
  '..KAAAAAAAAAAK..',
  'KKAAKBBBBBBBBK..',
  '.KK.KBBBBWWKWWK.',
  '....KBBBBWKWKWK.',
  '....KBBBBWWKWWK.',
  '....KBBBBBBBBBK.',
  '...KDBBBBBBBBDK.',
  '...KDBBBBBBBBDK.',
  '....KDDDDDDDDK..',
  '.....KBKKBBK....',
  '....KSSK.KSSK...',
  '...KWWWK.KWWWK..',
  '...KKKKK.KKKKK..',
];

const _classicRun3 = [
  '................',
  '.....KKKKKK.....',
  '....KLLLLLLK....',
  '...KLLBBBBBBK...',
  'KK.AAAAAAAAAAK..',
  '.KK.KBBBBBBBBK..',
  '....KBBBBWWKWWK.',
  '....KBBBBWKWKWK.',
  '....KBBBBWWKWWK.',
  '....KBBBBBBBBBK.',
  '...KDBBBBBBBBDK.',
  '...KDBBBBBBBBDK.',
  '....KDDDDDDDDK..',
  '.....KBBK.......',
  '....KSSWK.......',
  '....KKKKK.......',
];

const _classicFlip0 = [
  '................',
  '....KKKKKKKK....',
  '...KLLLLBBBBK...',
  '..KLBBBBWWKWWK..',
  '..KBBBBBWKWKWK..',
  '..KAAAAAAAAAAK..',
  'KKAAKBBBBBBBBK..',
  '..KDBBBBBBBBDK..',
  '...KDDDDDDDDK...',
  '...KSSK..KSSK...',
  '...KKK....KKK...',
  '................',
  '................',
  '................',
  '................',
  '................',
];

const _classicFlip1 = [
  '................',
  '.....KKKKKK.....',
  '....KDDAAALK....',
  '...KDDAAABLLK...',
  '..KSSKBBBBLLK...',
  '..KSSKBBWWBBK...',
  '...KKKBBWKWBK...',
  '....KDBBWWBBK...',
  '....KDBBBBBBK...',
  '.....KDDDDDK....',
  '......KAAK......',
  '.......KK.......',
  '................',
  '................',
  '................',
  '................',
];

const _classicFlip2 = [
  '................',
  '....KKKKKKKK....',
  '...KSSK..KSSK...',
  '..KDDDDDDDDDDK..',
  '..KBBBBBBBBBBK..',
  '..KAAAAAAAAAAK..',
  '..KWWKWWBBBBKAAK',
  '..KWKWKWBBBBK.KK',
  '..KBBBBLLLLLK...',
  '...KKKKKKKKK....',
  '................',
  '................',
  '................',
  '................',
  '................',
  '................',
];

const _classicFlip3 = [
  '................',
  '......KAAK......',
  '.....KDDDDDK....',
  '....KBBBBBBK....',
  '...KBBWWBBKSSK..',
  '...KBWKWWBKSSK..',
  '...KLLBBWWK.KK..',
  '...KLLBBAAK.....',
  '....KDDAAAK.....',
  '.....KKKKKK.....',
  '................',
  '................',
  '................',
  '................',
  '................',
  '................',
];

const heroPreviewRows = [
  '..................G.............',
  '.............G...GYG...G........',
  '.............YG.GYIYG.GY........',
  '.............GYGYWIGYGYG........',
  '............VGGGGGGGGGGGV.......',
  '..........VVHTUUUUUTTTTHHV......',
  '.........VHTUYYUUTTTTTTTHHV.....',
  '........VHTUUTTTTTHHTTUTTHV.....',
  '.......VHTUTTTTHHFFJHHTTTTHV....',
  '.......VHTTTHHHFFFFFFFHHHTHV....',
  '......VHTTHHJFFKKKFFFFFKKHHV....',
  '.....VHTUTHFFFKWWKFFFFFWKFV.....',
  '....VHTTTHFJFFFWKEFFFFFKEFK.....',
  '...VHTUHTHJJFFFWEEFFFFFEEFK.....',
  '..VHTTHHTHYGFFPPFFFFFJFFPK......',
  '.VHTTHVHTHWGJFFFFFFRRFFFK.......',
  '.VHTHVHTTHHVVJJFFFFFFJJKK.......',
  '..VHVHTHHTVKLWWFJJJWWLK.........',
  '...VHTUHTVKLWLBGWWGBLWLK........',
  '..VHTTHHVKLBLDBBIGBBDLBLK.......',
  '.VHTTHVVKFFKDBBLWLBBDKFFK.......',
  '.VHHV..KJFK.KGGGAGGGK.KFJK......',
  '..VV...KKK.KLBBLWLBBLK.KKK......',
  '..........KLBBLWWWLBBLK.........',
  '.........KLBLBLWLWLBLBLK........',
  '........KLLBBLWWLWWLBBLLK.......',
  '.......KLWBLBLWLWLWLBLBWLK......',
  '......KLBBBBDLWWLWWLDBBBBLK.....',
  '.....KDLWLLBDLLWWWLLDBLLWLDK....',
  '....KWWLWWLWWLWWLWWLWWLWWLWWK...',
  '.....KKKKKKKKKKKKKKKKKKKKKKK....',
  '...........KSSK...KSSK..........',
];

const starlightRows = [
  '..................W.............',
  '.............W...WYW...W........',
  '............GYG.WYIYW.GYG.......',
  '.............GWGWYIYWGWG........',
  '..........W..VGGWWYWWGGV..W.....',
  '.........WYWVTTUUUUUUTTTVWYW....',
  '........WYGWUTWTTUUUTTUTTWGW....',
  '.........VUTUTTUUTTHTTTTUTV.....',
  '........VUTUTHHTTFFJHTTUTTHV....',
  '.......VUTTHTHTFFFFFFFHTHTHV....',
  '......VUTTWHJFFKKKFFFFFKKHHV....',
  '.....VTTTWYWFFKWWKFFFFFWKFV.....',
  '....VUTTHFWJFFFWKEFFFFFKEFK.....',
  '...VUTHTTWHJFFFWEEFFFFFEEFK.....',
  '..VTTHTTTWYGFFPPFFFFFJFFPK......',
  '.VUTTHVHTHWGJFFFFFFRRFFFK.......',
  'VUTTTVTUTHHVVJJFFFFFFJJKK.......',
  'VUTHVUTTHGVKWWMFJJJMWWK.........',
  '.VTHVTHWWYKMLWBGWWGBWLMK........',
  '..VHTTWYWLKLBDBIYIBDBLLK........',
  '.VUTTHWWKFFKWLBBIBBLWKFFK.......',
  '.VTTHV.KJFK.KMWWYWWMK.KFJK......',
  '..VHV..KKK.KLBBMWMBBLK.KKK......',
  '...V......KLBWWMYMWWBLK.........',
  '.........KLLWQWGYGWQWLLK........',
  '........KBBWQBWMWMWBQWBBK.......',
  '.......KLWBYWBWLWLWBYWBWLK......',
  '......KMWWWBBWLLYLLWBBWWWMK.....',
  '.....KMMGMMMWLLYYYLLWMMMGMMK....',
  '....KWWLLWWMGWWLYLWWGMWWLLWWK...',
  '.....KKQKKKKQKKWWWKKQKKKKQKK....',
  '...........KSSK...KSSK..........',
];

void drawStarlight(Canvas canvas, double x, double y, double side, double time) {
  final paint = pixelPaint();
  const points = [(0.01,0.22),(0.96,0.46),(0.14,0.77),(0.85,0.83),(0.53,0.02),(0.50,0.80)];
  for (var i=0; i<points.length; i++) {
    final pulse = (1 + math.sin(time*5 + i*2.35)) / 2;
    final dx=x+side*points[i].$1;
    final dy=y+side*points[i].$2;
    final r=side*(.028+.07*pulse);
    paint.color = (i.isEven ? const Color(0xff96ffff) : const Color(0xfffff3af)).withValues(alpha: .25+.75*pulse);
    canvas.drawRect(Rect.fromCenter(center: Offset(dx,dy),width:r*2,height:1.2),paint);
    canvas.drawRect(Rect.fromCenter(center: Offset(dx,dy),width:1.2,height:r*2.4),paint);
    canvas.drawRect(Rect.fromCenter(center: Offset(dx,dy),width:1.8,height:1.8),paint..color=GamePalette.white);
  }
}

const _coinPalette = <String, Color>{
  'K': GamePalette.black,
  'Y': GamePalette.goldBright,
  'G': GamePalette.goldMid,
  'D': GamePalette.goldDark,
  'W': GamePalette.white,
};

const _coin0 = [
  '...KKKKKK...',
  '..KYYYYYYK..',
  '.KYYGGGGYYK.',
  'KYGGWWWWGGYK',
  'KYGGWGGDGGYK',
  'KYGGWGGDGGYK',
  'KYGGWGGDGGYK',
  'KYGGWGGDGGYK',
  'KYGGDDDDGGYK',
  '.KDDGGGGDDK.',
  '..KDDDDDDK..',
  '...KKKKKK...',
];

const _coin1 = [
  '....KKKK....',
  '...KYYYYK...',
  '..KYYGGYYK..',
  '..KYGWWGYK..',
  '..KYGWGGYK..',
  '..KYGWGGYK..',
  '..KYGWGGYK..',
  '..KYGDGGYK..',
  '..KYDDDDYK..',
  '..KDDGGDDK..',
  '...KDDDDK...',
  '....KKKK....',
];

const _coin2 = [
  '.....KK.....',
  '....KYYK....',
  '....KWWK....',
  '....KYGK....',
  '....KYGK....',
  '....KYGK....',
  '....KYGK....',
  '....KGDK....',
  '....KGDK....',
  '....KDDK....',
  '....KDDK....',
  '.....KK.....',
];

const _robotPalette = <String, Color>{
  'K': GamePalette.black,
  'R': GamePalette.robotRed,
  'D': GamePalette.robotDark,
  'S': GamePalette.steel,
  'M': GamePalette.steelDark,
  'Y': GamePalette.goldBright,
  'W': GamePalette.white,
};

const _robot0 = [
  '.......KK.......',
  '......KYYK......',
  '.......KK.......',
  '....KKKKKKKK....',
  '...KRRRRRRRRK...',
  '..KRRRRRRRRRRK..',
  '.KRRKWWKKRRRRRK.',
  '.KRRKWYKKDDDDDK.',
  '.KRRKKKKKDDDDDK.',
  '..KSSSSSSSSSSK..',
  '..KSSMMMMMMSSK..',
  '.KKSSSSSSSSSSKK.',
  'KMMK........KMMK',
  'KYYK........KYYK',
  '.KK..........KK.',
  '................',
];

const _robot1 = [
  '.......KK.......',
  '......KWWK......',
  '.......KK.......',
  '....KKKKKKKK....',
  '...KRRRRRRRRK...',
  '..KRRRRRRRRRRK..',
  '.KRRKWWKKRRRRRK.',
  '.KRRKWYKKDDDDDK.',
  '.KRRKKKKKDDDDDK.',
  '..KSSSSSSSSSSK..',
  '..KSSMMMMMMSSK..',
  '.KKSSSSSSSSSSKK.',
  '.KMMK......KMMK.',
  '.KYYK......KYYK.',
  '..KK........KK..',
  '................',
];

const _spikesPalette = <String, Color>{
  'K': GamePalette.black,
  'W': GamePalette.white,
  'S': GamePalette.steel,
  'M': GamePalette.steelDark,
};

const _spikes = [
  '...KK......KK...',
  '...KWK....KWK...',
  '..KWSK....KWSK..',
  '..KWSMK..KWSMK..',
  '.KWSSMK..KWSSMK.',
  '.KWSSMMKKWSSMMK.',
  'KWSSSMMKWSSSMMK.',
  'KWSSSMMKWSSSMMK.',
  'KWSSSMMKWSSSMMK.',
  'KWSSSMMKWSSSMMK.',
  'KWSSSMMKWSSSMMK.',
  'KKKKKKKKKKKKKKKK',
];

const _groundPalette = <String, Color>{
  'K': GamePalette.black,
  'L': GamePalette.grassBright,
  'G': GamePalette.grassMid,
  'D': GamePalette.grassDark,
  'O': GamePalette.dirtOrange,
  'B': GamePalette.dirtBrown,
  'S': GamePalette.dirtDark,
};

List<String> _buildGroundTile() {
  final rows = <String>[
    'KKKKKKKKKKKKKKKK',
    'LLLLLLLLLLLLLLLL',
    'LLGLLLGLLLGLLLGL',
    'GGGGGGGGGGGGGGGG',
    'GDDGGDDGGDDGGDDG',
    'DDDDDDDDDDDDDDDD',
  ];
  for (var y = 6; y < 27; y++) {
    final rowInBrick = (y - 6) % 5;
    final brickRow = (y - 6) ~/ 5;
    final offset = (brickRow % 2) * 4;
    final buf = StringBuffer();
    for (var x = 0; x < 16; x++) {
      final bx = (x + offset) % 8;
      if (rowInBrick == 4 || bx == 7) {
        buf.write('S');
      } else if (rowInBrick == 0 && bx < 6) {
        buf.write('O');
      } else {
        buf.write('B');
      }
    }
    rows.add(buf.toString());
  }
  return rows;
}

const _drone0 = [
  'WWWWWW....WWWWWW',
  '..KK........KK..',
  '..KSSKKKKKKSSK..',
  '.KRRRRRRRRRRRRK.',
  'KRRKWWKKKKRRDDDK',
  'KRRKWYKKKKDDDDDK',
  '.KRRRRRRRRRRRRK.',
  '..KSSSSSSSSSSK..',
  '...KK..YY..KK...',
  '.......YY.......',
  '................',
  '................',
];

const _drone1 = [
  '..WWWW....WWWW..',
  '..KK........KK..',
  '..KSSKKKKKKSSK..',
  '.KRRRRRRRRRRRRK.',
  'KRRKWWKKKKRRDDDK',
  'KRRKWYKKKKDDDDDK',
  '.KRRRRRRRRRRRRK.',
  '..KSSSSSSSSSSK..',
  '...KK..WW..KK...',
  '................',
  '................',
  '................',
];

const _springPalette = <String, Color>{
  'K': GamePalette.black,
  'R': GamePalette.accentRed,
  'Y': GamePalette.goldBright,
  'S': GamePalette.steel,
  'M': GamePalette.steelDark,
  'W': GamePalette.white,
};

const _spring0 = [
  '................',
  '................',
  '................',
  '..KKKKKKKKKKKK..',
  '.KRRRRRRRRWWWWK.',
  '.KKKKKKKKKKKKKK.',
  '...KSSMMMMSSK...',
  '....KMMSSMMK....',
  '...KSSMMMMSSK...',
  '..KKKKKKKKKKKK..',
  '.KMMMMMMMMMMMMK.',
  'KKKKKKKKKKKKKKKK',
];

const _spring1 = [
  '..KKKKKKKKKKKK..',
  '.KYYYYYYYYWWWWK.',
  '.KKKKKKKKKKKKKK.',
  '....KSSMMSSK....',
  '.....KSMMSK.....',
  '....KSSMMSSK....',
  '.....KSMMSK.....',
  '....KSSMMSSK....',
  '.....KSMMSK.....',
  '..KKKKKKKKKKKK..',
  '.KMMMMMMMMMMMMK.',
  'KKKKKKKKKKKKKKKK',
];

const _powerPalette = <String, Color>{
  'K': GamePalette.black,
  'C': GamePalette.accentCyan,
  'W': GamePalette.white,
  'B': GamePalette.skyDeep,
  'R': GamePalette.accentRed,
  'S': GamePalette.steel,
  'Y': GamePalette.goldBright,
};

const _shieldItem = [
  '....KKKKKK....',
  '..KKCCCCCCKK..',
  '.KCCWWWWWWCCK.',
  'KCWWCCCCCCWWCK',
  'KCWCCCCCCCCWCK',
  'KCWCCCCCCCCWCK',
  'KCWCCBBBBCCWCK',
  'KCWCCBBBBCCWCK',
  'KCWCCCCCCCCWCK',
  'KCWCCCCCCCCWCK',
  'KCWWCCCCCCWWCK',
  '.KCCWWWWWWCCK.',
  '..KKCCCCCCKK..',
  '....KKKKKK....',
];

const _magnetItem = [
  '..KKKK..KKKK..',
  '.KSSSSKKSSSSK.',
  '.KSSSSKKSSSSK.',
  '.KRRRRKKRRRRK.',
  '.KRRRRKKRRRRK.',
  '.KRRRRKKRRRRK.',
  '.KRRRRKKRRRRK.',
  '.KRRRRRRRRRRK.',
  '..KRRRRRRRRK..',
  '...KKKKKKKK...',
  '..............',
  '..............',
];

const _dashItem = [
  '......KK......',
  '.....KYYK.....',
  '....KYYYYK....',
  '...KYWWWWYK...',
  '.KKYYYYYYYYKK.',
  'KYYYYWWWWYYYYK',
  '.KYYYYYYYYYYK.',
  '..KYYYYYYYYK..',
  '...KYYRRYYK...',
  '..KYYRKKRYYK..',
  '.KYYK....KYYK.',
  '..KK......KK..',
];

const _chargerPalette = <String, Color>{
  'K': GamePalette.black,
  'R': GamePalette.robotDark,
  'A': GamePalette.accentRed,
  'Y': GamePalette.goldBright,
  'S': GamePalette.steel,
  'W': GamePalette.white,
};

const _charger0 = [
  '....KKKKKKKK....',
  '..KKRRRRRRRRKK..',
  '.KRRAAWWWWAAARK.',
  'KRRAAWKYYKWAAARK',
  'KRRRRKKKKKKRRRRK',
  'KSSSSSSSSSSSSSSK',
  '.KKKKKKKKKKKKKK.',
  '..KYYK....KYYK..',
  '..KSSK....KSSK..',
  '...KK......KK...',
];

const _charger1 = [
  '....KKKKKKKK....',
  '..KKRRRRRRRRKK..',
  '.KRRAAWWWWAAARK.',
  'KRRAAWKWWKWAAARK',
  'KRRRRKKKKKKRRRRK',
  'KSSSSSSSSSSSSSSK',
  '.KKKKKKKKKKKKKK.',
  '...KYYK..KYYK...',
  '...KSSK..KSSK...',
  '....KK....KK....',
];

const _platformTile = [
  'KKKKKKKKKKKKKKKK',
  'LLLLLLLLLLLLLLLL',
  'GGGGGGGGGGGGGGGG',
  'DDDDDDDDDDDDDDDD',
  'KBBBBKBBBBKBBBBK',
  'KOOOOKOOOOKOOOOK',
  'KKKKKKKKKKKKKKKK',
];

const _bridgePalette = <String, Color>{
  'K': GamePalette.black,
  'T': GamePalette.trunk,
  'B': GamePalette.trunkDark,
  'O': GamePalette.dirtOrange,
};

const _bridgeTile = [
  'KKKKKKKKKKKKKKKK',
  'OOOOOTOOOOOTOOOO',
  'TTTTTBTTTTTBTTTT',
  'BBBBBBBBBBBBBBBB',
  'KKKKKKKKKKKKKKKK',
];

const _sceneryPalette = <String, Color>{
  'W': GamePalette.cloudLight,
  'C': GamePalette.cloudShadow,
  'M': GamePalette.mtnLight,
  'D': GamePalette.mtnDark,
  'S': GamePalette.mtnCap,
  'T': GamePalette.trunk,
  'B': GamePalette.trunkDark,
  'L': GamePalette.grassBright,
  'G': GamePalette.grassMid,
  'E': GamePalette.grassDark,
  'K': GamePalette.black,
};

const _cloud = [
  '.......WWWWWW...........',
  '.....WWWWWWWWWW.........',
  '...WWWWWWWWWWWWWW.......',
  '..WWWWWWWWWWWWWWWWWWW...',
  '.WWWWWWWWWWWWWWWWWWWWWW.',
  'WWWWWWWWWWWWWWWWWWWWWWWW',
  'CCCCCCCCCCCCCCCCCCCCCCCC',
  '.CCCCCCCCCCCCCCCCCCCCCC.',
];

const _mountain = [
  '...............SS...............',
  '..............SSSS..............',
  '.............SSSSSS.............',
  '............SSSMMDDD............',
  '...........SSMMMMDDDD...........',
  '..........SSMMMMMDDDDD..........',
  '.........MMMMMMMDDDDDDD.........',
  '........MMMMMMMMDDDDDDDD........',
  '.......MMMMMMMMMDDDDDDDDD.......',
  '......MMMMMMMMMMDDDDDDDDDD......',
  '.....MMMMMMMMMMMDDDDDDDDDDD.....',
  '....MMMMMMMMMMMMDDDDDDDDDDDD....',
  '...MMMMMMMMMMMMMDDDDDDDDDDDDD...',
  '..MMMMMMMMMMMMMMDDDDDDDDDDDDDD..',
  '.MMMMMMMMMMMMMMMDDDDDDDDDDDDDDD.',
  'MMMMMMMMMMMMMMMMDDDDDDDDDDDDDDDD',
];

const _palm = [
  '....GGGG....GGGG....',
  '..GGLLLLGGGGLLLLGG..',
  '.GLLLEEEGGGGEEELLLG.',
  'GLEEE..GLLLLG..EEELG',
  '.......GGGGGG.......',
  '....GGGEEEEEEGGG....',
  '..GGLLL......LLLGG..',
  '.GLEEE...TT...EEELG.',
  '.........TB.........',
  '........TTB.........',
  '........TTB.........',
  '.......TTB..........',
  '.......TTB..........',
  '.......TTB..........',
  '........TTB.........',
  '........TTB.........',
  '........TTB.........',
  '........TTB.........',
  '........TTB.........',
  '........TTB.........',
];

const _pine = [
  '.........SS.........',
  '........SSSS........',
  '.......SSGGSS.......',
  '......SSGGGESS......',
  '........GGGG........',
  '......SSGGGGSS......',
  '.....SSGGGGGGSS.....',
  '....SSGGGGGGGESS....',
  '......GGGGGGEE......',
  '....SSGGGGGGGGSS....',
  '...SSGGGGGGGGGGSS...',
  '..SSGGGGGGGGGGGESS..',
  '....GGGGGGGGGGEE....',
  '..SSGGGGGGGGGGGGSS..',
  '.SSGGGGGGGGGGGGGGSS.',
  'SSGGGGGGGGGGGGGGGESS',
  '..EEEEEEEEEEEEEEEE..',
  '........TTB.........',
  '........TTB.........',
  '........TTB.........',
];

const _waterPalette = <String, Color>{
  'W': GamePalette.white,
  'L': GamePalette.accentCyan,
  'B': GamePalette.sky,
  'D': GamePalette.skyDeep,
  'N': GamePalette.panelBg,
};

List<String> _buildWaterTile() {
  final rows = <String>[
    'WWLLBBBBWWLLBBBB',
    'LLBBBBLLLLBBBBLL',
    'BBBBDDDDDDDDDDDD',
  ];
  for (var y = 3; y < 21; y++) {
    final buf = StringBuffer();
    for (var x = 0; x < 16; x++) {
      if (y % 5 == 0 && (x + y) % 6 < 2) {
        buf.write('L');
      } else if (y > 12) {
        buf.write((x + y) % 4 == 0 ? 'N' : 'D');
      } else {
        buf.write((x + y) % 3 == 0 ? 'B' : 'D');
      }
    }
    rows.add(buf.toString());
  }
  return rows;
}

const _flutterColors = {
  'K': Color(0xff402453), 'W': Color(0xfffff8e9),
  'B': Color(0xffad78de), 'D': Color(0xff7546ab), 'P': Color(0xffff97bd),
};
const _jellyColors = {
  'K': Color(0xff59294d), 'W': Color(0xfffff9ea),
  'B': Color(0xffff888e), 'D': Color(0xffdf4875), 'P': Color(0xffffd09e),
};
const _flutterUp = [
  '................',
  'K...K......K...K',
  'KK.KPKKKKKKPK.KK',
  'KBKKBBBBBBBBKKBK',
  'KDKBBWBBBBBBBKDK',
  'KDKBKKBBBBKKBKDK',
  '.KKBBKBBBBKBBDK.',
  '.KKPPBWBBWPPBDK.',
  '..KDBBBBBBBBBDK.',
  '...KDDDDDDDDDK..',
  '....KKKKKKKKK...',
  '................',
];
const _flutterDown = [
  '................',
  '....K......K....',
  '...KPKKKKKKPK...',
  '...KBBBBBBBBK...',
  '..KBBWBBBBBBBK..',
  '.KKBKKBBBBKKBKK.',
  'KBKBBKBBBBKBBDKK',
  'KDKPPBWBBWPPBDDK',
  'KKKDBBBBBBBBBDKK',
  'K..KDDDDDDDDDK.K',
  '....KKKKKKKKK...',
  '................',
];
const _jellyLong = [
  '......KKKK......',
  '....KKBBBBKK....',
  '...KBPWWBBBBK...',
  '..KBPBBBBBBBDK..',
  '..KBBKKBBKKBBDK.',
  '.KBBBKBBBBKBBBK.',
  '.KBBPPBKKBBPPDK.',
  '.KDDDBBDDBBDDDK.',
  '..KKDKKDDKKDKK..',
  '...KDK.KDK.KDK..',
  '..KDK..KK..KDK..',
  '...K........K...',
];
const _jellyShort = [
  '................',
  '.....KKKKKK.....',
  '...KKBPWWBBKK...',
  '..KBPBBBBBBBDK..',
  '.KBBBKKBBKKBBDK.',
  'KBBBBKBBBBKBBBDK',
  'KBBBPPBKKBBPPBDK',
  '.KDDDBBDDBBDDDK.',
  '..KKDKKDDKKDKK..',
  '...KK..KK..KK...',
  '................',
  '................',
];

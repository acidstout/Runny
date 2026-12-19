import 'dart:math';
import 'dart:ui';

import 'package:flame/components.dart';

import 'pixel_art.dart';

// A two-pixel grid keeps the coach, harness and riders aligned with the hero.
const _colors = <String, Color>{
  'K': Color(0xff21162f),
  'W': Color(0xfffffaf0),
  'C': Color(0xffc7d9ed),
  'D': Color(0xff7183ab),
  'B': Color(0xff3f4976),
  'G': Color(0xffffc145),
  'Y': Color(0xffffef9a),
  'R': Color(0xffd12e59),
  'P': Color(0xff791c51),
  'A': Color(0xff46efe0),
  'N': Color(0xff342053),
  'L': Color(0xffd0baff),
  'V': Color(0xff8760c4),
  'F': Color(0xffffacd4),
  'H': Color(0xffff5799),
  'M': Color(0xff7cedde),
};

const _horse = [
  '...........K..K....',
  '..........KWKKWK...',
  '.........KDWWWWK...',
  '........KDCWWKWK...',
  '.......KDBWWWGGWK..',
  '......KDBWWWRWWWCK.',
  'KKK...KBCWWGRKCCK..',
  'KCCKKKKWWWRWK.KK...',
  '.KDWCCWWWWGWK......',
  'KDKWRRRGGGRWK......',
  'DKKWPRGRRWCCK......',
  'K.KCWPWWCCCDK......',
  '..KDDCKKKDDK.......',
];

const _guard = [
  '..KKKKK.....',
  '.KRRRPRK....',
  'KRP.KGGK....',
  'KP.KWCCDK...',
  '..KWCCCDBK..',
  '..KGGGGGGK..',
  '..KDKAKAKK..',
  '..KDCBCDK...',
  '.KRGGGGGK...',
  'KRRKBDKWGKKK',
  'KRPWCKGYGGGK',
  'KPKCDKGRYRGK',
  'PKKGGKGRGRGK',
  'K.KBBKGRGRGK',
  '..KDDKKGRGK.',
  '..KKKK.KGK..',
];
const _coach = [
  'KKKKKKKKKKKKKKKKKKKKKKKK',
  'KWWWWWWWWWWWWWWWWWWWWWWK',
  'KFFHHFFHHFFFFHHFFHHFFHHK',
  '.KVLLVLLVWHHWHHWLLVLLVK.',
  '..KLVMLLWWHHHHWWLLMLVK..',
  '...KVLLVLLWHHWLLVLLVK...',
  '....KKVVVVVWWVVVVVKK....',
  '......KKKKKKKKKKKK......',
];
const _wheel = [
  '..KKKKK..',
  '.KWWLLVK.',
  'KWVNNNVVK',
  'KWNFNFNLK',
  'KLNHHHNLK',
  'KVNNHNNVK',
  'KVVNNNVVK',
  '.KVLLLVK.',
  '..KKKKK..',
];

class RoyalArt {
  late final Sprite coach, wheel, guard, horse, chestnut;
  final _paint = pixelPaint();
  Future<void> load() async {
    coach = await bakePixelSprite(_coach, _colors);
    wheel = await bakePixelSprite(_wheel, _colors);
    guard = await bakePixelSprite(_guard, _colors);
    horse = await bakePixelSprite(_horse, _colors);
    chestnut = await bakePixelSprite(_horse, {
      ..._colors,
      'W': const Color(0xffed9962),
      'C': const Color(0xffb0553d),
      'D': const Color(0xff6b3040),
      'B': const Color(0xff4a273c),
    });
  }

  static double front(int horses, int guards) =>
      34.0 +
      horses * 36 +
      (guards == 0
          ? 0
          : guards == 1
          ? 26
          : 44);

  void draw(Canvas c, int horses, int guards, double t) {
    if (horses == 0 && guards == 0) return;
    void box(double x, double y, double w, double h, String key) {
      _paint.color = _colors[key]!;
      c.drawRect(Rect.fromLTWH(x, y, w, h), _paint);
    }

    void sprite(Sprite s, double x, double y, double w, double h) {
      _paint.color = _colors['W']!;
      s.render(
        c,
        position: Vector2(x, y),
        size: Vector2(w, h),
        overridePaint: _paint,
      );
    }

    if (horses > 0) {
      box(30, 18, horses * 36.0 - 10, 4, 'K');
      box(30, 19, horses * 36.0 - 10, 2, 'F');
      sprite(coach, -8, 16, 48, 12);
      // A soft trail of starlight powers the coach.
      for (var i = 0; i < 4; i++) {
        final phase = (t * .75 + i / 4) % 1;
        final x = -10 - (phase * 28).roundToDouble();
        final y = 21 + (sin(phase * pi * 2 + i * 2) * 7).roundToDouble();
        final r = 1 + (sin(phase * pi) * 2).roundToDouble();
        box(x - r, y, 2 * r + 1, 1, i.isEven ? 'M' : 'F');
        box(x, y - r, 1, 2 * r + 1, 'W');
      }
      for (int i = 0; i < horses; i++) {
        final x = 34.0 + i * 36;
        final phase = t * 13 + i * 2;
        final y = sin(phase * 2).roundToDouble();
        for (int j = 0; j < 4; j++) {
          final root = x + (j < 2 ? 8 : 20) + (j % 2) * 2;
          final stride = (sin(phase + j * pi + (j < 2 ? 0 : pi / 2)) * 4)
              .roundToDouble();
          box(root, 22 + y, 4, 5, 'K');
          box(root + stride / 2, 25 + y, 4, 4, j.isEven ? 'D' : 'C');
          box(root + stride, 28 + y, 5, 3, 'K');
        }
        sprite(i == 0 ? horse : chestnut, x, y, 38, 26);
      }
      for (final x in [-5.0, 24.0]) {
        sprite(wheel, x, 20, 13.5, 13.5);
      }
    }
    for (int i = guards - 1; i >= 0; i--) {
      final x = front(horses, 0) + 2 + i * 18;
      c.save();
      c.translate(0, -16.0 * i);
      final step = sin(t * 16 + i * pi).roundToDouble();
      box(x + 5 + step * 2, 26, 6, 6, 'K');
      box(x + 12 - step * 2, 26, 6, 6, 'K');
      sprite(guard, x, step.abs(), 24, 32);
      c.restore();
    }
  }
}

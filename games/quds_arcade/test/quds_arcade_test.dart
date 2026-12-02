import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:quds/interpreter.dart';
import 'package:quds_arcade/arcade_catalog.dart';
import 'package:quds_arcade/main.dart';
import 'package:quds_arcade/rpg_games_pack.dart';

void main() {
  test(
      'Unified Quds Arcade catalog includes Horizon 3D, 5 RPG games & 70+ Studio games',
      () {
    final catalog = buildQudsArcadeCatalog();
    expect(catalog.length, greaterThanOrEqualTo(75));
    expect(catalog.any((g) => g.id == 'quds_horizon_3d' && g.isHorizonFlagship),
        isTrue);

    final rpgs = catalog
        .where((g) => g.categories.contains(ArcadeCategory.rpg))
        .toList();
    expect(rpgs.length, 5);
    expect(
      rpgs.map((g) => g.id),
      containsAll([
        'rpg_quds_knight_3d',
        'rpg_crystal_dungeon',
        'rpg_chronicles_turn',
        'rpg_sky_guardian',
        'rpg_cyber_neon_quest',
      ]),
    );

    final worlds3d = catalog
        .where((g) => g.categories.contains(ArcadeCategory.worlds3d))
        .toList();
    expect(worlds3d.length, greaterThanOrEqualTo(12));
  });

  test(
      'All 5 brand-new RPG games compile, render & execute RPG actions cleanly',
      () async {
    final actionMap = <String, List<String>>{
      'rpg_quds_knight_3d': ['slash', 'nova', 'cam', 'heal'],
      'rpg_crystal_dungeon': ['fireball', 'dash', 'potion'],
      'rpg_chronicles_turn': ['slash', 'fire', 'guard', 'upgrade'],
      'rpg_sky_guardian': ['storm', 'ward'],
      'rpg_cyber_neon_quest': ['katana', 'hack', 'repair', 'upgrade'],
    };

    for (final tpl in rpgGameTemplates) {
      final session = QudsSession(
        policy: QudsExecutionPolicy.standard(
          maxSteps: 600000,
          maxCallDepth: 128,
          maxCollectionLength: 50000,
          timeout: const Duration(seconds: 12),
        ),
      );
      final ws = tpl.builder();
      session.attachWorkspace(ws);
      final entrySrc = ws.readFile(ws.entryPoint)!;

      final boot = await session.run(
        entrySrc,
        file: ws.entryPoint,
        interactiveInputs: const {
          '__quds_anim_t': 0.016,
          '__quds_anim_dt': 0.016,
          '__quds_anim_frame': 1,
          '__quds_pointer': {'x': 0.2, 'y': 0.1, 'down': true},
        },
      );
      expect(
        boot.succeeded,
        isTrue,
        reason: '${tpl.id} failed initial boot: ${boot.error}',
      );
      expect(
        boot.outputs.isNotEmpty,
        isTrue,
        reason: '${tpl.id} produced no visual scene output',
      );

      final actions = actionMap[tpl.id] ?? const <String>[];
      var frame = 2;
      for (final act in actions) {
        final step = await session.updateInteractiveInputs({
          '__quds_anim_t': frame * 0.032,
          '__quds_anim_dt': 0.032,
          '__quds_anim_frame': frame,
          '__quds_pointer': {'x': 0.3, 'y': -0.2, 'down': true},
          '__quds_ui_event': {'action': act, 'seq': frame},
        });
        expect(
          step.succeeded,
          isTrue,
          reason: '${tpl.id} failed on action "$act": ${step.error}',
        );
        frame++;
      }

      await session.dispose();
    }
  });

  testWidgets(
      'QudsArcadeApp renders cleanly, filters RPG category, searches & toggles language',
      (tester) async {
    tester.view.physicalSize = const Size(1080, 2340);
    tester.view.devicePixelRatio = 2.5;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(const QudsArcadeApp());
    await tester.pump();

    expect(find.byKey(const Key('spotlight_quds_horizon_3d')), findsOneWidget);
    expect(find.byKey(const Key('cat_rpg')), findsOneWidget);

    // Filter to RPG category
    await tester.tap(find.byKey(const Key('cat_rpg')));
    await tester.pumpAndSettle();

    expect(
        find.byKey(const Key('game_card_rpg_quds_knight_3d')), findsOneWidget);
    expect(
        find.byKey(const Key('game_card_rpg_crystal_dungeon')), findsOneWidget);

    // Search filter
    await tester.enterText(
        find.byKey(const Key('arcade_search_field')), 'الأساطير');
    await tester.pumpAndSettle();
    expect(
        find.byKey(const Key('game_card_rpg_chronicles_turn')), findsOneWidget);

    // Language toggle AR -> EN
    await tester.tap(find.byKey(const Key('arcade_lang_toggle')));
    await tester.pumpAndSettle();
    expect(find.text('Quds Arcade'), findsOneWidget);
  });
}

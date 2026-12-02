// ignore_for_file: avoid_relative_lib_imports
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:quds/interpreter.dart';
import '../.dart_tool/quds/out/lib/arcade_catalog.dart';
import '../.dart_tool/quds/out/lib/main.dart';
import '../.dart_tool/quds/out/lib/rpg_games_pack.dart';

void main() {
  test(
      'Unified Quds Arcade catalog includes Horizon 3D, 5 multi-file RPG games with covers & 70+ Studio games',
      () {
    final catalog = buildQudsArcadeCatalog();
    expect(catalog.length, greaterThanOrEqualTo(75));
    expect(
      catalog.any((g) => g.id == 'quds_horizon_3d' && g.isHorizonFlagship),
      isTrue,
    );

    final rpgs = catalog.where((g) => g.isRpg).toList();
    expect(rpgs.length, 5);
    for (final rpg in rpgs) {
      expect(rpg.bannerAsset, isNotNull, reason: '${rpg.id} missing 16:9 art');
      expect(rpg.controlsAr, isNotNull);
      expect(rpg.controlsEn, isNotNull);
      final ws = rpg.template!.builder();
      expect(
        ws.files.length,
        greaterThanOrEqualTo(3),
        reason: '${rpg.id} should be a multi-file Quds project',
      );
    }
  });

  test(
      'All 5 multi-file high-craft RPG games compile, render & execute RPG skills cleanly',
      () async {
    final actionMap = <String, List<String>>{
      'rpg_quds_knight_3d': ['slash', 'nova', 'shield', 'forge', 'heal', 'cam'],
      'rpg_crystal_dungeon': ['dash', 'fireball', 'forge', 'potion'],
      'rpg_chronicles_turn': ['slash', 'fire', 'guard', 'upgrade', 'heal'],
      'rpg_sky_guardian': ['storm', 'ward', 'rune'],
      'rpg_cyber_neon_quest': ['katana', 'hack', 'repair', 'upgrade'],
    };

    for (final tpl in buildRpgGameTemplates()) {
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
      'QudsArcadeApp 4-tab console UI, RPG Arena, Game Detail Sheet & Studio Code Editor work cleanly',
      (tester) async {
    tester.view.physicalSize = const Size(1080, 2340);
    tester.view.devicePixelRatio = 2.5;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(QudsArcadeApp());
    await tester.pump();

    // 1. Discover tab
    expect(find.byKey(const Key('spotlight_quds_horizon_3d')), findsOneWidget);

    // 2. Switch to RPG Arena tab
    await tester.tap(find.byKey(const Key('nav_rpg')));
    await tester.pumpAndSettle();
    expect(
      find.byKey(const Key('rpg_showcase_rpg_quds_knight_3d')),
      findsOneWidget,
    );

    // 3. Open Quds Studio Code Editor & File Explorer directly for Quds Knight 3D RPG
    await tester.tap(find.byKey(const Key('rpg_code_rpg_quds_knight_3d')));
    await tester.pumpAndSettle();
    expect(find.byKey(const Key('editor_tab_main.quds')), findsOneWidget);
    expect(
      find.byKey(const Key('editor_tab_rpg/chapters.quds')),
      findsOneWidget,
    );
    expect(
      find.byKey(const Key('editor_tab_assets/campaign.json')),
      findsOneWidget,
    );
    expect(find.byKey(const Key('editor_run_game_btn')), findsOneWidget);

    // Switch to rpg/chapters.quds tab inside the live editor
    await tester.ensureVisible(
      find.byKey(const Key('editor_tab_rpg/chapters.quds')),
    );
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const Key('editor_tab_rpg/chapters.quds')));
    await tester.pumpAndSettle();

    // Navigate back to Quds Arcade
    await tester.tap(find.byKey(const Key('editor_back_btn')));
    await tester.pumpAndSettle();

    // 4. Switch to Library tab & search
    await tester.tap(find.byKey(const Key('nav_library')));
    await tester.pumpAndSettle();
    await tester.enterText(
      find.byKey(const Key('arcade_search_field')),
      'الفرسان',
    );
    await tester.pumpAndSettle();
    expect(
      find.byKey(const Key('game_card_rpg_chronicles_turn')),
      findsOneWidget,
    );

    // 5. Switch to Code Studio tab & verify Horizon 3D is listed
    await tester.tap(find.byKey(const Key('nav_studio')));
    await tester.pumpAndSettle();
    expect(
      find.byKey(const Key('studio_row_quds_horizon_3d')),
      findsOneWidget,
    );

    // 6. Toggle language AR -> EN
    await tester.tap(find.byKey(const Key('arcade_lang_toggle')));
    await tester.pumpAndSettle();
    expect(find.text('Quds Arcade'), findsOneWidget);
  });
}

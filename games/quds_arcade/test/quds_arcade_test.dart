// ignore_for_file: avoid_relative_lib_imports
import 'dart:io';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:quds/editor_engine.dart';
import 'package:quds/interpreter.dart';
import 'package:quds_studio/standalone_app_page.dart';
import '../.dart_tool/quds/out/lib/arcade_catalog.dart';
import '../.dart_tool/quds/out/lib/arcade_sprites_pack.dart';
import '../.dart_tool/quds/out/lib/game_project_packager.dart';
import '../.dart_tool/quds/out/lib/main.dart';

void main() {
  test(
      'Curated Quds Arcade catalog has 13 unique, duplicate-free 2D & 3D flagship games with bespoke covers',
      () {
    final catalog = buildQudsArcadeCatalog();
    expect(catalog.length, 13);

    // Zero duplicate IDs or Arabic/English names
    expect(catalog.map((g) => g.id).toSet().length, 13);
    expect(catalog.map((g) => g.nameAr).toSet().length, 13);
    expect(catalog.map((g) => g.nameEn).toSet().length, 13);

    final games3d = catalog.where((g) => g.is3D).toList();
    final games2d = catalog.where((g) => !g.is3D).toList();
    expect(games3d.length, 6);
    expect(games2d.length, 7);

    for (final g in catalog) {
      expect(g.bannerAsset, isNotNull, reason: '${g.id} missing bespoke cover');
      expect(g.controlsAr, isNotNull);
      expect(g.controlsEn, isNotNull);
      if (!g.isHorizonFlagship) {
        expect(g.template, isNotNull, reason: '${g.id} missing template');
      }
    }
  });

  test(
      'All curated 2D & 3D template games boot and render visual scenes cleanly in QudsSession',
      () async {
    final catalog = buildQudsArcadeCatalog();
    for (final game in catalog) {
      if (game.isHorizonFlagship || game.template == null) continue;
      final session = QudsSession(
        policy: QudsExecutionPolicy.standard(
          maxSteps: 600000,
          maxCallDepth: 128,
          maxCollectionLength: 50000,
          timeout: const Duration(seconds: 12),
        ),
      );
      final ws = game.template!.builder();
      session.attachWorkspace(ws);
      final entrySrc = ws.readFile(ws.entryPoint)!;
      final boot = await session.run(
        entrySrc,
        file: ws.entryPoint,
        interactiveInputs: const {
          '__quds_anim_t': 0.016,
          '__quds_anim_dt': 0.016,
          '__quds_anim_frame': 1,
          '__quds_pointer': {'x': 0.15, 'y': 0.05, 'down': true},
        },
      );
      expect(
        boot.succeeded,
        isTrue,
        reason: '${game.id} failed initial boot: ${boot.error}',
      );
      expect(
        boot.outputs.isNotEmpty,
        isTrue,
        reason: '${game.id} produced no visual output',
      );
      await session.dispose();
    }
  });

  test(
      'Every .quds file across all 12 hydrated game projects analyzes with ZERO QudsEditorEngine errors',
      () {
    final catalog = buildQudsArcadeCatalog();
    var analyzedFiles = 0;

    for (final game in catalog) {
      QudsWorkspace base;
      if (game.isHorizonFlagship) {
        base = QudsWorkspace(
          name: 'quds_horizon_3d',
          entryPoint: 'quds/baseline/main.quds',
        );
        const horizonFiles = [
          'quds/baseline/main.quds',
          'quds/baseline/hud.quds',
          'quds/ota_releases/v1_1_0/main.quds',
          'quds/ota_releases/v1_1_0/hud.quds',
          'quds/ota_releases/v1_2_0/main.quds',
          'quds/ota_releases/v1_2_0/hud.quds',
        ];
        for (final rel in horizonFiles) {
          final f = File('../quds_horizon_3d/$rel');
          expect(f.existsSync(), isTrue, reason: 'Missing Horizon file: $rel');
          base.writeFile(rel, f.readAsStringSync());
        }
      } else {
        base = game.template!.builder();
      }

      final full = hydrateFullGameProject(game, base);
      final engine = QudsEditorEngine(workspace: full);

      for (final entry in full.files.entries) {
        if (!entry.key.endsWith('.quds')) continue;
        analyzedFiles++;
        final analysis = engine.analyze(entry.value, file: entry.key);
        final errors = analysis.diagnostics
            .where((d) => d.severity == QudsDiagnosticSeverity.error)
            .toList();
        expect(
          errors,
          isEmpty,
          reason:
              '${game.id} -> ${entry.key} has editor errors: ${errors.map((e) => 'L${e.line}:${e.code} ${e.message}').join('; ')}',
        );
      }
    }

    // Verify we checked substantial coverage across all 13 games
    expect(analyzedFiles, greaterThanOrEqualTo(33));
  });

  test(
      'Dawn Wings (Flappy Bird) renders real transparent PNG sprites, responds to tap-anywhere flapping, and preserves all 6 sprites in .qpkg',
      () async {
    final catalog = buildQudsArcadeCatalog();
    final dawn = catalog.firstWhere((g) => g.id == 'dawn_wings_flappy');
    final ws = dawn.template!.builder();

    const spriteFiles = {
      'assets/sprites/bird_up.png': 'assets/dawn_wings/bird_up.png',
      'assets/sprites/bird_mid.png': 'assets/dawn_wings/bird_mid.png',
      'assets/sprites/bird_down.png': 'assets/dawn_wings/bird_down.png',
      'assets/sprites/pillar.png': 'assets/dawn_wings/pillar.png',
      'assets/sprites/skyline.png': 'assets/dawn_wings/skyline.png',
      'assets/sprites/ground.png': 'assets/dawn_wings/ground.png',
    };
    for (final e in spriteFiles.entries) {
      final f = File(e.value);
      expect(f.existsSync(), isTrue, reason: 'Missing sprite file: ${e.value}');
      ws.writeAssetBytes(e.key, f.readAsBytesSync());
    }

    final session = QudsSession(
      allowTopLevelRebind: true,
      policy: QudsExecutionPolicy.standard(
        maxSteps: 600000,
        maxCallDepth: 128,
        maxCollectionLength: 50000,
        timeout: const Duration(seconds: 12),
      ),
    );
    session.attachWorkspace(ws);
    final entrySrc = ws.readFile(ws.entryPoint)!;

    // Frame 1: Ready state (bobbing goldfinch + real PNG textures)
    final readyRes = await session.run(
      entrySrc,
      file: ws.entryPoint,
      interactiveInputs: const {
        '__quds_anim_t': 0.1,
        '__quds_anim_dt': 0.016,
        '__quds_anim_frame': 1,
        '__quds_pointer': {'x': 0.0, 'y': 0.0, 'down': false, 'taps': 0},
      },
    );
    expect(readyRes.succeeded, isTrue, reason: '${readyRes.error}');
    final readyScene =
        readyRes.outputs.whereType<QudsGeometrySceneOutput>().single;
    final spritePrims =
        readyScene.primitives.whereType<QudsGeoSprite>().toList();
    expect(spritePrims.length, greaterThanOrEqualTo(11));
    expect(
        readyScene.textures.containsKey('assets/sprites/pillar.png'), isTrue);
    expect(
        readyScene.textures.containsKey('assets/sprites/skyline.png'), isTrue);
    expect(
        readyScene.textures.containsKey('assets/sprites/ground.png'), isTrue);
    expect(
      readyScene.textures.values
          .any((uri) => uri.startsWith('data:image/png;base64,')),
      isTrue,
    );

    // Frames 2..20: Tap anywhere to launch & flap through the dawn sky
    final seenBirdSprites = <String>{};
    double? lastBirdY;
    for (var frame = 2; frame <= 20; frame++) {
      final taps = frame >= 12 ? 2 : 1;
      final step = await session.run(
        entrySrc,
        file: ws.entryPoint,
        interactiveInputs: {
          '__quds_anim_t': frame * 0.016,
          '__quds_anim_dt': 0.016,
          '__quds_anim_frame': frame,
          '__quds_pointer': {
            'x': 0.1,
            'y': 0.2,
            'down': frame == 2 || frame == 12,
            'taps': taps,
          },
        },
      );
      expect(step.succeeded, isTrue,
          reason: 'Frame $frame failed: ${step.error}');
      final sc = step.outputs.whereType<QudsGeometrySceneOutput>().single;
      final bird = sc.primitives
          .whereType<QudsGeoSprite>()
          .firstWhere((s) => s.id == 'goldfinch');
      seenBirdSprites.add(bird.image);
      lastBirdY = bird.y;
    }
    expect(seenBirdSprites.length, greaterThanOrEqualTo(2));
    expect(lastBirdY, isNotNull);
    await session.dispose();

    // Verify all 6 PNG binary sprites survive .qpkg signed packaging & import!
    final full = hydrateFullGameProject(dawn, ws);
    final qpkg = packageGameAsQpkg(dawn, full);
    final imported = importGameFromQpkgBytes(qpkg.bytes);
    expect(imported.verifiedSignature, isTrue);
    for (final key in spriteFiles.keys) {
      expect(
        imported.workspace.binaryAssets.containsKey(key),
        isTrue,
        reason: 'Imported .qpkg missing sprite asset $key',
      );
    }
  });

  test(
      'Pure-Quds project packager exports valid signed .qpkg, standalone .zip & .qproj and round-trips into a playable game',
      () async {
    final catalog = buildQudsArcadeCatalog();
    final knight = catalog.firstWhere((g) => g.id == 'rpg_quds_knight_3d');
    final baseWs = knight.template!.builder();

    // 1. Full standalone project hydration
    final full = hydrateFullGameProject(knight, baseWs);
    expect(full.files.containsKey('pubspec.yaml'), isTrue);
    expect(full.files.containsKey('quds_game.json'), isTrue);
    expect(full.files.containsKey('README.md'), isTrue);
    expect(full.files.containsKey('lib/standalone_app.quds'), isTrue);
    expect(full.files.containsKey('main.quds'), isTrue);
    expect(full.files.containsKey('rpg/chapters.quds'), isTrue);

    // 2. Signed .qpkg packaging & verified import round-trip
    final qpkgArt = packageGameAsQpkg(knight, full);
    expect(qpkgArt.format, 'qpkg');
    expect(qpkgArt.signed, isTrue);
    expect(qpkgArt.bytes.length, greaterThan(200));
    expect(qpkgArt.copyableText, startsWith('QPKG_B64:'));

    final importedQpkg = importGameFromQpkgBytes(qpkgArt.bytes);
    expect(importedQpkg.format, 'qpkg');
    expect(importedQpkg.verifiedSignature, isTrue);
    expect(importedQpkg.entry.id, 'rpg_quds_knight_3d');
    expect(importedQpkg.entry.isImported, isTrue);
    expect(importedQpkg.workspace.files.containsKey('pubspec.yaml'), isTrue);
    expect(
        importedQpkg.workspace.files.containsKey('rpg/chapters.quds'), isTrue);

    // Verify imported .qpkg game executes cleanly
    final session = QudsSession(
      policy: QudsExecutionPolicy.standard(
        maxSteps: 600000,
        maxCallDepth: 128,
        maxCollectionLength: 50000,
      ),
    );
    session.attachWorkspace(importedQpkg.workspace);
    final runRes = await session.run(
      importedQpkg.workspace.readFile(importedQpkg.workspace.entryPoint)!,
      file: importedQpkg.workspace.entryPoint,
      interactiveInputs: const {
        '__quds_anim_t': 0.016,
        '__quds_anim_dt': 0.016,
        '__quds_anim_frame': 1,
      },
    );
    expect(runRes.succeeded, isTrue, reason: '${runRes.error}');
    await session.dispose();

    // Also verify Base64 transfer text round-trip
    final importedB64 = importGameFromText(qpkgArt.copyableText!);
    expect(importedB64.verifiedSignature, isTrue);
    expect(importedB64.entry.id, 'rpg_quds_knight_3d');

    // 3. Pure-Quds standalone .zip archive validation (PK\x03\x04 + PK\x05\x06)
    final zipArt = packageGameAsZip(knight, full);
    expect(zipArt.format, 'zip');
    expect(zipArt.fileName, 'rpg_quds_knight_3d_project.zip');
    expect(zipArt.bytes[0], 0x50); // 'P'
    expect(zipArt.bytes[1], 0x4B); // 'K'
    expect(zipArt.bytes[2], 0x03);
    expect(zipArt.bytes[3], 0x04);
    expect(zipArt.fileCount, full.files.length + full.binaryAssets.length);

    // 4. .qproj JSON round-trip
    final qprojArt = packageGameAsQproj(knight, full);
    final importedQproj = importGameFromText(qprojArt.copyableText!);
    expect(importedQproj.format, 'qproj');
    expect(importedQproj.entry.id, 'rpg_quds_knight_3d');
  });

  testWidgets(
      'Calm QudsArcadeApp Gallery, Project File Explorer + Studio IDE, Export Sheet & Bundles tab work cleanly',
      (tester) async {
    tester.view.physicalSize = const Size(1280, 900);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(QudsArcadeApp());
    await tester.pumpAndSettle();

    // 1. Calm Gallery spotlight & 3D/2D filtering
    expect(find.byKey(const Key('spotlight_quds_horizon_3d')), findsOneWidget);
    await tester.tap(find.byKey(const Key('filter_cat_worlds3d')));
    await tester.pumpAndSettle();
    expect(find.byKey(const Key('game_card_game_3d_pro_billiards')),
        findsOneWidget);

    await tester.tap(find.byKey(const Key('filter_cat_worlds2d')));
    await tester.pumpAndSettle();
    expect(find.byKey(const Key('game_card_game_prism_laser_citadel')),
        findsOneWidget);

    // 2. Switch to Projects IDE tab & open Knight 3D in full Project Explorer + Editor
    await tester.tap(find.byKey(const Key('nav_studio')));
    await tester.pumpAndSettle();
    expect(
        find.byKey(const Key('studio_row_rpg_quds_knight_3d')), findsOneWidget);

    await tester.tap(find.byKey(const Key('studio_open_rpg_quds_knight_3d')));
    await tester.pumpAndSettle();

    // Verify full standalone project files inside hierarchical Project Explorer
    expect(find.byKey(const Key('explorer_file_pubspec.yaml')), findsOneWidget);
    expect(
        find.byKey(const Key('explorer_file_quds_game.json')), findsOneWidget);
    expect(find.byKey(const Key('explorer_file_README.md')), findsOneWidget);
    expect(find.byKey(const Key('explorer_file_main.quds')), findsOneWidget);
    expect(find.byKey(const Key('explorer_file_rpg/chapters.quds')),
        findsOneWidget);
    expect(find.byKey(const Key('editor_run_game_btn')), findsOneWidget);

    // Open rpg/chapters.quds from the Project Explorer tree
    await tester.tap(find.byKey(const Key('explorer_file_rpg/chapters.quds')));
    await tester.pumpAndSettle();

    // Open Package & Export Sheet directly from the IDE
    await tester.tap(find.byKey(const Key('editor_export_btn')));
    await tester.pumpAndSettle();
    expect(find.byKey(const Key('export_btn_qpkg')), findsOneWidget);
    expect(find.byKey(const Key('export_btn_zip')), findsOneWidget);
    expect(find.byKey(const Key('export_btn_qproj')), findsOneWidget);

    // Close modal & return to home
    Navigator.of(tester.element(find.byKey(const Key('export_btn_qpkg'))))
        .pop();
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const Key('editor_back_btn')));
    await tester.pumpAndSettle();

    // 3. Switch to Bundles & Favorites tab
    await tester.tap(find.byKey(const Key('nav_exports')));
    await tester.pumpAndSettle();

    // 4. Switch back to Gallery & toggle language AR -> EN
    await tester.tap(find.byKey(const Key('nav_gallery')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const Key('arcade_lang_toggle')));
    await tester.pumpAndSettle();
    expect(find.text('Quds Arcade'), findsOneWidget);
    // Verify Dawn Wings launch from Gallery attaches all 6 real PNG sprites and uses compact controls
    await tester.tap(find.byKey(const Key('nav_gallery')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const Key('filter_cat_worlds2d')));
    await tester.pumpAndSettle();
    final playDawn = find.descendant(
      of: find.byKey(const Key('game_card_dawn_wings_flappy')),
      matching: find.byType(FilledButton),
    );
    expect(playDawn, findsOneWidget);
    await tester.ensureVisible(playDawn);
    await tester.tap(playDawn);
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    await tester.pump(const Duration(milliseconds: 300));

    final standalone = tester.widget<QudsStandaloneAppPage>(
      find.byType(QudsStandaloneAppPage),
    );
    expect(standalone.compactControls, isTrue);
    expect(standalone.workspace, isNotNull);
    for (final spritePath in const [
      'assets/sprites/bird_up.png',
      'assets/sprites/bird_mid.png',
      'assets/sprites/bird_down.png',
      'assets/sprites/pillar.png',
      'assets/sprites/skyline.png',
      'assets/sprites/ground.png',
    ]) {
      expect(
        standalone.workspace!.binaryAssets.containsKey(spritePath),
        isTrue,
        reason: 'Gallery launch of Dawn Wings missing sprite $spritePath',
      );
    }
    expect(
      standalone.workspace!.binaryAssets
          .containsKey('assets/sprites/star_coin.png'),
      isTrue,
      reason: 'Gallery launch of Dawn Wings missing star_coin.png',
    );
  });

  test(
      'All 6 remaining 2D Arcade games attach and render real hand-painted PNG sprites with zero errors',
      () async {
    final catalog = buildQudsArcadeCatalog();
    const gameIds = [
      'rpg_chronicles_turn',
      'rpg_crystal_dungeon',
      'game_golden_archer_siege',
      'game_crystal_cavern_climber',
      'game_quds_citadel_defense',
      'game_prism_laser_citadel',
    ];

    for (final id in gameIds) {
      final game = catalog.firstWhere((g) => g.id == id);
      final ws = game.template!.builder();
      final entries = arcadeSpriteEntriesForGame(id);
      expect(entries, isNotEmpty, reason: '$id has no sprite entries');

      for (final pair in entries) {
        final f = File(pair[1]);
        expect(f.existsSync(), isTrue, reason: 'Missing PNG file: ${pair[1]}');
        ws.writeAssetBytes(pair[0], f.readAsBytesSync());
      }

      final session = QudsSession(
        allowTopLevelRebind: true,
        policy: QudsExecutionPolicy.standard(
          maxSteps: 600000,
          maxCallDepth: 128,
          maxCollectionLength: 50000,
          timeout: const Duration(seconds: 12),
        ),
      );
      session.attachWorkspace(ws);
      final entrySrc = ws.readFile(ws.entryPoint)!;
      final res = await session.run(
        entrySrc,
        file: ws.entryPoint,
        interactiveInputs: const {
          '__quds_anim_t': 0.5,
          '__quds_anim_dt': 0.016,
          '__quds_anim_frame': 30,
          '__quds_pointer': {'x': 0.1, 'y': 0.1, 'down': false, 'taps': 0},
        },
      );
      expect(res.succeeded, isTrue, reason: '$id failed: ${res.error}');
      final scene = res.outputs.whereType<QudsGeometrySceneOutput>().single;
      final sprites = scene.primitives.whereType<QudsGeoSprite>().toList();
      expect(
        sprites.length,
        greaterThanOrEqualTo(2),
        reason: '$id rendered only ${sprites.length} QudsGeoSprite primitives',
      );
      expect(
        scene.textures.values
            .any((uri) => uri.startsWith('data:image/png;base64,')),
        isTrue,
        reason: '$id did not resolve any real PNG textures',
      );
      await session.dispose();
    }
  });
}

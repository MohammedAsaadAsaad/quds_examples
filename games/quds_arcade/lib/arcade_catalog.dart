/// Unified Game Catalog for **Quds Arcade**:
/// Unites Quds Horizon 3D (Flagship 3D Story Campaign), 5 brand-new playable
/// RPG games, and all 72+ Quds Studio 2D & 3D games into clean gaming genres.
library;

import 'package:flutter/material.dart';
import 'package:quds_studio/project_templates.dart';

import 'rpg_games_pack.dart';

enum ArcadeCategory {
  all,
  rpg,
  worlds3d,
  actionSpace,
  racingPlatformer,
  defensePhysics,
  puzzlesLogic,
  boardStrategy,
  arcadeMind,
}

extension ArcadeCategoryExt on ArcadeCategory {
  String label(bool isArabic) => switch (this) {
        ArcadeCategory.all => isArabic ? '🔥 الكل' : '🔥 All Games',
        ArcadeCategory.rpg =>
          isArabic ? '⚔️ تقمّص الأدوار RPG' : '⚔️ RPG Games',
        ArcadeCategory.worlds3d => isArabic ? '🧊 عالم 3D' : '🧊 3D Worlds',
        ArcadeCategory.actionSpace =>
          isArabic ? '🚀 أكشن وفضاء' : '🚀 Action & Space',
        ArcadeCategory.racingPlatformer =>
          isArabic ? '🏎️ سباق ومنصات' : '🏎️ Racing & Reflex',
        ArcadeCategory.defensePhysics =>
          isArabic ? '🏰 فيزياء ودفاع' : '🏰 Defense & Physics',
        ArcadeCategory.puzzlesLogic =>
          isArabic ? '🧩 ألغاز ومنطق' : '🧩 Puzzles & Logic',
        ArcadeCategory.boardStrategy =>
          isArabic ? '♟️ طاولة وذكاء' : '♟️ Board & AI',
        ArcadeCategory.arcadeMind =>
          isArabic ? '🎯 أركيد وسرعة' : '🎯 Arcade & Mind',
      };

  Color get color => switch (this) {
        ArcadeCategory.all => const Color(0xFF06B6D4),
        ArcadeCategory.rpg => const Color(0xFFF59E0B),
        ArcadeCategory.worlds3d => const Color(0xFF38BDF8),
        ArcadeCategory.actionSpace => const Color(0xFFEC4899),
        ArcadeCategory.racingPlatformer => const Color(0xFF10B981),
        ArcadeCategory.defensePhysics => const Color(0xFFFB7185),
        ArcadeCategory.puzzlesLogic => const Color(0xFFA855F7),
        ArcadeCategory.boardStrategy => const Color(0xFFEAB308),
        ArcadeCategory.arcadeMind => const Color(0xFFF472B6),
      };

  IconData get icon => switch (this) {
        ArcadeCategory.all => Icons.local_fire_department_rounded,
        ArcadeCategory.rpg => Icons.shield_rounded,
        ArcadeCategory.worlds3d => Icons.view_in_ar_rounded,
        ArcadeCategory.actionSpace => Icons.rocket_launch_rounded,
        ArcadeCategory.racingPlatformer => Icons.directions_car_filled_rounded,
        ArcadeCategory.defensePhysics => Icons.fort_rounded,
        ArcadeCategory.puzzlesLogic => Icons.extension_rounded,
        ArcadeCategory.boardStrategy => Icons.grid_on_rounded,
        ArcadeCategory.arcadeMind => Icons.sports_esports_rounded,
      };
}

class ArcadeGameEntry {
  const ArcadeGameEntry({
    required this.id,
    required this.nameAr,
    required this.nameEn,
    required this.subtitleAr,
    required this.subtitleEn,
    required this.icon,
    required this.accentColor,
    required this.primaryCategory,
    required this.categories,
    this.stagesCount = 5,
    this.is3D = false,
    this.isRpg = false,
    this.isNew = false,
    this.isHorizonFlagship = false,
    this.bannerAsset,
    this.template,
  });

  final String id;
  final String nameAr;
  final String nameEn;
  final String subtitleAr;
  final String subtitleEn;
  final IconData icon;
  final Color accentColor;
  final ArcadeCategory primaryCategory;
  final Set<ArcadeCategory> categories;
  final int stagesCount;
  final bool is3D;
  final bool isRpg;
  final bool isNew;
  final bool isHorizonFlagship;
  final String? bannerAsset;
  final StudioProjectTemplate? template;
}

ArcadeCategory _mapStudioGenre(GameGenre g) => switch (g) {
      GameGenre.games3d => ArcadeCategory.worlds3d,
      GameGenre.actionSpace => ArcadeCategory.actionSpace,
      GameGenre.puzzlesLogic => ArcadeCategory.puzzlesLogic,
      GameGenre.boardStrategy => ArcadeCategory.boardStrategy,
      GameGenre.racingPlatformer => ArcadeCategory.racingPlatformer,
      GameGenre.defensePhysics => ArcadeCategory.defensePhysics,
      GameGenre.arcadeMind => ArcadeCategory.arcadeMind,
    };

/// Builds the complete unified catalog:
/// Horizon 3D + 5 Brand-New RPG Games + All 72+ Quds Studio Games.
List<ArcadeGameEntry> buildQudsArcadeCatalog() {
  final list = <ArcadeGameEntry>[
    // 1. Flagship 3D Story Campaign: Quds Horizon 3D
    const ArcadeGameEntry(
      id: 'quds_horizon_3d',
      nameAr: '✈️ أفق القدس 3D: حراس النور',
      nameEn: '✈️ Quds Horizon 3D: Guardians of Light',
      subtitleAr:
          'حملة قصة 5 فصول · نيترو فيزيائي وخطوط سرعة · 6 أوضاع كاميرا · 4 مجسمات .obj حقيقية · تحديثات CodePush حية',
      subtitleEn:
          '5-Chapter 3D Story Campaign · Physical Nitro slipstream · 6 Camera Modes · 4 Real .obj Models · Live CodePush',
      icon: Icons.flight_takeoff_rounded,
      accentColor: Color(0xFF06B6D4),
      primaryCategory: ArcadeCategory.worlds3d,
      categories: {ArcadeCategory.all, ArcadeCategory.worlds3d},
      stagesCount: 5,
      is3D: true,
      isNew: true,
      isHorizonFlagship: true,
      bannerAsset: 'assets/textures/splash_hero.jpg',
    ),
  ];

  // 2. All 5 Brand-New Handcrafted RPG Games
  for (final rpg in rpgGameTemplates) {
    final is3dRpg = rpg.gameGenre == GameGenre.games3d;
    list.add(
      ArcadeGameEntry(
        id: rpg.id,
        nameAr: rpg.nameAr,
        nameEn: rpg.nameEn,
        subtitleAr: rpg.subtitleAr,
        subtitleEn: rpg.subtitleEn,
        icon: rpg.icon,
        accentColor: rpg.accentColor,
        primaryCategory: ArcadeCategory.rpg,
        categories: {
          ArcadeCategory.all,
          ArcadeCategory.rpg,
          if (is3dRpg) ArcadeCategory.worlds3d,
        },
        stagesCount: rpg.stagesCount,
        is3D: is3dRpg,
        isRpg: true,
        isNew: true,
        bannerAsset: rpg.id == 'rpg_quds_knight_3d'
            ? 'assets/arcade/rpg_banner.jpg'
            : null,
        template: rpg,
      ),
    );
  }

  // 3. All 72+ Quds Studio Games (categorized cleanly by genre)
  final seenIds = {for (final e in list) e.id};
  for (final tpl in studioProjectTemplates) {
    if (resolveWorkspaceSection(tpl) != WorkspaceSection.gamesHub) continue;
    if (seenIds.contains(tpl.id)) continue;
    seenIds.add(tpl.id);
    final genre = resolveGameGenre(tpl);
    final cat = _mapStudioGenre(genre);
    list.add(
      ArcadeGameEntry(
        id: tpl.id,
        nameAr: tpl.nameAr,
        nameEn: tpl.nameEn,
        subtitleAr: tpl.subtitleAr,
        subtitleEn: tpl.subtitleEn,
        icon: tpl.icon,
        accentColor: tpl.accentColor,
        primaryCategory: cat,
        categories: {ArcadeCategory.all, cat},
        stagesCount: tpl.stagesCount,
        is3D: genre == GameGenre.games3d,
        template: tpl,
      ),
    );
  }

  return list;
}

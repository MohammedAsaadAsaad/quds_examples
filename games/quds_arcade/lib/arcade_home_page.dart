/// Console-grade Neon Gaming UI for **Quds Arcade** (`أركيد قدس`):
/// - Featured Hero Spotlight Carousel (Quds Horizon 3D + Quds Knight 3D RPG + Chronicles RPG)
/// - 9 Categorized Gaming Genres including dedicated `⚔️ تقمّص الأدوار RPG` & `🧊 عالم 3D`
/// - Live Search, Favorites filter, Recently Played rail, and Arcade XP / Rank progression
/// - 1-Tap Full-Screen Launch for Horizon 3D (`QudsCodePushGameApp`), 5 RPG games & 72+ Studio games
library;

import 'package:flutter/material.dart';
import 'package:quds_studio/standalone_app_page.dart';

import 'arcade_catalog.dart';
import 'horizon_launcher_page.dart';

class QudsArcadeHomePage extends StatefulWidget {
  const QudsArcadeHomePage({
    super.key,
    required this.isArabic,
    required this.onToggleLanguage,
  });

  final bool isArabic;
  final VoidCallback onToggleLanguage;

  @override
  State<QudsArcadeHomePage> createState() => _QudsArcadeHomePageState();
}

class _QudsArcadeHomePageState extends State<QudsArcadeHomePage> {
  late final List<ArcadeGameEntry> _catalog = buildQudsArcadeCatalog();
  final TextEditingController _searchCtrl = TextEditingController();
  final PageController _heroCtrl = PageController(viewportFraction: 0.92);

  ArcadeCategory _selectedCategory = ArcadeCategory.all;
  String _query = '';
  bool _favoritesOnly = false;
  int _heroPage = 0;
  int _playerXp = 120;
  final Set<String> _favorites = {'quds_horizon_3d', 'rpg_quds_knight_3d'};
  final List<String> _recentlyPlayed = [];

  String t(String ar, String en) => widget.isArabic ? ar : en;

  @override
  void dispose() {
    _searchCtrl.dispose();
    _heroCtrl.dispose();
    super.dispose();
  }

  List<ArcadeGameEntry> get _featuredGames => [
        for (final id in [
          'quds_horizon_3d',
          'rpg_quds_knight_3d',
          'rpg_chronicles_turn',
        ])
          ..._catalog.where((g) => g.id == id),
      ];

  int _countFor(ArcadeCategory cat) =>
      _catalog.where((g) => g.categories.contains(cat)).length;

  List<ArcadeGameEntry> get _filteredGames {
    final q = _query.trim().toLowerCase();
    return [
      for (final g in _catalog)
        if (g.categories.contains(_selectedCategory))
          if (!_favoritesOnly || _favorites.contains(g.id))
            if (q.isEmpty ||
                g.nameAr.toLowerCase().contains(q) ||
                g.nameEn.toLowerCase().contains(q) ||
                g.subtitleAr.toLowerCase().contains(q) ||
                g.subtitleEn.toLowerCase().contains(q))
              g,
    ];
  }

  String get _playerRank {
    if (_playerXp >= 400) return t('أسطورة قدس', 'Quds Legend');
    if (_playerXp >= 220) return t('محترف أركيد', 'Pro Gamer');
    return t('مستكشف الأفق', 'Horizon Explorer');
  }

  int get _playerLevel => (_playerXp ~/ 100) + 1;

  void _launchGame(ArcadeGameEntry game) {
    setState(() {
      _playerXp += 25;
      _recentlyPlayed.remove(game.id);
      _recentlyPlayed.insert(0, game.id);
      if (_recentlyPlayed.length > 8) {
        _recentlyPlayed.removeLast();
      }
    });

    if (game.isHorizonFlagship) {
      Navigator.of(context).push(
        MaterialPageRoute<void>(
          builder: (_) => HorizonArcadeLauncherPage(isArabic: widget.isArabic),
        ),
      );
      return;
    }

    final tpl = game.template;
    if (tpl == null) return;
    final ws = tpl.builder();
    Navigator.of(context).push(
      MaterialPageRoute<void>(
        builder: (_) => QudsStandaloneAppPage(
          title: widget.isArabic ? tpl.nameAr : tpl.nameEn,
          isArabic: widget.isArabic,
          isDark: true,
          workspace: ws,
          icon: tpl.icon,
          accentColor: tpl.accentColor,
          usesSystemBridge: tpl.usesSystemBridgePolicy,
          usesBenchmarkPolicy: tpl.usesBenchmarkPolicy,
        ),
      ),
    );
  }

  void _toggleFavorite(String id) {
    setState(() {
      if (_favorites.contains(id)) {
        _favorites.remove(id);
      } else {
        _favorites.add(id);
      }
    });
  }

  @override
  Widget build(BuildContext context) {
    final filtered = _filteredGames;
    final featured = _featuredGames;
    final totalCount = _catalog.length;
    final rpgCount = _countFor(ArcadeCategory.rpg);
    final count3d = _countFor(ArcadeCategory.worlds3d);

    return Directionality(
      textDirection: widget.isArabic ? TextDirection.rtl : TextDirection.ltr,
      child: Scaffold(
        backgroundColor: const Color(0xFF050814),
        body: Container(
          decoration: const BoxDecoration(
            gradient: RadialGradient(
              center: Alignment(0.0, -0.85),
              radius: 1.35,
              colors: [
                Color(0xFF131B3A),
                Color(0xFF080D20),
                Color(0xFF050814),
              ],
            ),
          ),
          child: SafeArea(
            child: CustomScrollView(
              slivers: [
                // 1. Top Console Header & Player Profile Bar
                SliverToBoxAdapter(
                  child: Padding(
                    padding: const EdgeInsets.fromLTRB(16, 12, 16, 10),
                    child: _buildTopHeader(totalCount, rpgCount, count3d),
                  ),
                ),

                // 2. Hero Featured Spotlight Carousel (when not searching)
                if (_query.isEmpty &&
                    !_favoritesOnly &&
                    _selectedCategory == ArcadeCategory.all)
                  SliverToBoxAdapter(
                    child: Column(
                      children: [
                        SizedBox(
                          height: 196,
                          child: PageView.builder(
                            controller: _heroCtrl,
                            itemCount: featured.length,
                            onPageChanged: (i) => setState(() => _heroPage = i),
                            itemBuilder: (_, i) =>
                                _buildSpotlightCard(featured[i]),
                          ),
                        ),
                        const SizedBox(height: 8),
                        Row(
                          mainAxisAlignment: MainAxisAlignment.center,
                          children: [
                            for (var i = 0; i < featured.length; i++)
                              AnimatedContainer(
                                duration: const Duration(milliseconds: 220),
                                margin:
                                    const EdgeInsets.symmetric(horizontal: 3),
                                width: _heroPage == i ? 22 : 7,
                                height: 6,
                                decoration: BoxDecoration(
                                  borderRadius: BorderRadius.circular(4),
                                  color: _heroPage == i
                                      ? featured[i].accentColor
                                      : Colors.white24,
                                ),
                              ),
                          ],
                        ),
                      ],
                    ),
                  ),

                // 3. Recently Played Strip
                if (_recentlyPlayed.isNotEmpty)
                  SliverToBoxAdapter(
                    child: _buildRecentRail(),
                  ),

                // 4. Search Bar & Category Pills
                SliverToBoxAdapter(
                  child: Padding(
                    padding: const EdgeInsets.fromLTRB(16, 14, 16, 6),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        _buildSearchRow(),
                        const SizedBox(height: 12),
                        SizedBox(
                          height: 40,
                          child: ListView.separated(
                            scrollDirection: Axis.horizontal,
                            itemCount: ArcadeCategory.values.length,
                            separatorBuilder: (_, __) =>
                                const SizedBox(width: 8),
                            itemBuilder: (_, idx) {
                              final cat = ArcadeCategory.values[idx];
                              final selected = _selectedCategory == cat;
                              final count = _countFor(cat);
                              return InkWell(
                                key: Key('cat_${cat.name}'),
                                borderRadius: BorderRadius.circular(20),
                                onTap: () =>
                                    setState(() => _selectedCategory = cat),
                                child: AnimatedContainer(
                                  duration: const Duration(milliseconds: 180),
                                  padding: const EdgeInsets.symmetric(
                                    horizontal: 13,
                                    vertical: 8,
                                  ),
                                  decoration: BoxDecoration(
                                    gradient: selected
                                        ? LinearGradient(
                                            colors: [
                                              cat.color,
                                              cat.color.withValues(alpha: 0.7),
                                            ],
                                          )
                                        : null,
                                    color: selected
                                        ? null
                                        : const Color(0xFF0E152B),
                                    borderRadius: BorderRadius.circular(20),
                                    border: Border.all(
                                      color: selected
                                          ? Colors.white54
                                          : cat.color.withValues(alpha: 0.35),
                                    ),
                                    boxShadow: selected
                                        ? [
                                            BoxShadow(
                                              color: cat.color
                                                  .withValues(alpha: 0.4),
                                              blurRadius: 12,
                                            ),
                                          ]
                                        : null,
                                  ),
                                  child: Row(
                                    mainAxisSize: MainAxisSize.min,
                                    children: [
                                      Text(
                                        cat.label(widget.isArabic),
                                        style: TextStyle(
                                          color: selected
                                              ? Colors.white
                                              : Colors.white
                                                  .withValues(alpha: 0.85),
                                          fontWeight: FontWeight.w800,
                                          fontSize: 12,
                                        ),
                                      ),
                                      const SizedBox(width: 6),
                                      Container(
                                        padding: const EdgeInsets.symmetric(
                                          horizontal: 6,
                                          vertical: 1.5,
                                        ),
                                        decoration: BoxDecoration(
                                          color: selected
                                              ? Colors.black26
                                              : cat.color
                                                  .withValues(alpha: 0.2),
                                          borderRadius:
                                              BorderRadius.circular(10),
                                        ),
                                        child: Text(
                                          '$count',
                                          style: TextStyle(
                                            color: selected
                                                ? Colors.white
                                                : cat.color,
                                            fontSize: 10.5,
                                            fontWeight: FontWeight.w900,
                                          ),
                                        ),
                                      ),
                                    ],
                                  ),
                                ),
                              );
                            },
                          ),
                        ),
                        const SizedBox(height: 12),
                        Row(
                          children: [
                            Expanded(
                              child: Text(
                                _favoritesOnly
                                    ? t('❤️ ألعابك المفضلة (${filtered.length})',
                                        '❤️ Your Favorites (${filtered.length})')
                                    : '${_selectedCategory.label(widget.isArabic)} (${filtered.length})',
                                style: const TextStyle(
                                  color: Colors.white,
                                  fontSize: 15,
                                  fontWeight: FontWeight.w900,
                                ),
                                overflow: TextOverflow.ellipsis,
                              ),
                            ),
                            if (_selectedCategory == ArcadeCategory.rpg)
                              Container(
                                padding: const EdgeInsets.symmetric(
                                  horizontal: 9,
                                  vertical: 3,
                                ),
                                decoration: BoxDecoration(
                                  color: const Color(0x33F59E0B),
                                  borderRadius: BorderRadius.circular(12),
                                  border: Border.all(
                                    color: const Color(0x99F59E0B),
                                  ),
                                ),
                                child: Text(
                                  t('جديد · RPG', 'NEW · RPG'),
                                  style: const TextStyle(
                                    color: Color(0xFFFDE047),
                                    fontSize: 10.5,
                                    fontWeight: FontWeight.w900,
                                  ),
                                ),
                              ),
                          ],
                        ),
                      ],
                    ),
                  ),
                ),

                // 5. Responsive Neon Game Grid
                if (filtered.isEmpty)
                  SliverFillRemaining(
                    hasScrollBody: false,
                    child: Center(
                      child: Padding(
                        padding: const EdgeInsets.all(24),
                        child: Column(
                          mainAxisSize: MainAxisSize.min,
                          children: [
                            const Icon(
                              Icons.sports_esports_outlined,
                              size: 52,
                              color: Colors.white24,
                            ),
                            const SizedBox(height: 10),
                            Text(
                              t('لا توجد ألعاب مطابقة لبحثك حالياً',
                                  'No matching games found'),
                              style: const TextStyle(
                                color: Colors.white60,
                                fontWeight: FontWeight.w700,
                              ),
                            ),
                          ],
                        ),
                      ),
                    ),
                  )
                else
                  SliverPadding(
                    padding: const EdgeInsets.fromLTRB(16, 6, 16, 28),
                    sliver: SliverLayoutBuilder(
                      builder: (_, constraints) {
                        final w = constraints.crossAxisExtent;
                        final cols = w >= 1000
                            ? 4
                            : w >= 660
                                ? 3
                                : 2;
                        return SliverGrid(
                          gridDelegate:
                              SliverGridDelegateWithFixedCrossAxisCount(
                            crossAxisCount: cols,
                            mainAxisSpacing: 12,
                            crossAxisSpacing: 12,
                            childAspectRatio: w >= 660 ? 0.86 : 0.78,
                          ),
                          delegate: SliverChildBuilderDelegate(
                            (_, index) => _buildGameCard(filtered[index]),
                            childCount: filtered.length,
                          ),
                        );
                      },
                    ),
                  ),
              ],
            ),
          ),
        ),
      ),
    );
  }

  Widget _buildTopHeader(int totalCount, int rpgCount, int count3d) {
    return Row(
      children: [
        Container(
          width: 48,
          height: 48,
          decoration: BoxDecoration(
            borderRadius: BorderRadius.circular(14),
            border: Border.all(color: const Color(0xAA06B6D4), width: 1.5),
            boxShadow: const [
              BoxShadow(color: Color(0x5506B6D4), blurRadius: 14),
            ],
          ),
          clipBehavior: Clip.antiAlias,
          child: Image.asset(
            'assets/arcade/arcade_icon.jpg',
            fit: BoxFit.cover,
          ),
        ),
        const SizedBox(width: 11),
        Expanded(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                children: [
                  Flexible(
                    child: Text(
                      t('أركيد قدس', 'Quds Arcade'),
                      style: const TextStyle(
                        color: Colors.white,
                        fontSize: 19,
                        fontWeight: FontWeight.w900,
                        letterSpacing: 0.2,
                      ),
                      overflow: TextOverflow.ellipsis,
                    ),
                  ),
                  const SizedBox(width: 7),
                  Container(
                    padding:
                        const EdgeInsets.symmetric(horizontal: 7, vertical: 2),
                    decoration: BoxDecoration(
                      gradient: const LinearGradient(
                        colors: [Color(0xFF06B6D4), Color(0xFF8B5CF6)],
                      ),
                      borderRadius: BorderRadius.circular(10),
                    ),
                    child: Text(
                      t('$totalCount لعبة', '$totalCount Games'),
                      style: const TextStyle(
                        color: Colors.white,
                        fontSize: 10.5,
                        fontWeight: FontWeight.w900,
                      ),
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 2),
              Text(
                t('LV $_playerLevel · $_playerRank · $rpgCount RPG · $count3d 3D',
                    'LV $_playerLevel · $_playerRank · $rpgCount RPG · $count3d 3D'),
                style: TextStyle(
                  color: Colors.white.withValues(alpha: 0.7),
                  fontSize: 11.2,
                  fontWeight: FontWeight.w700,
                ),
                overflow: TextOverflow.ellipsis,
              ),
            ],
          ),
        ),
        const SizedBox(width: 6),
        _headerIconBtn(
          key: const Key('arcade_favorites_toggle'),
          icon: _favoritesOnly
              ? Icons.favorite_rounded
              : Icons.favorite_border_rounded,
          color: _favoritesOnly ? const Color(0xFFEC4899) : Colors.white70,
          active: _favoritesOnly,
          onTap: () => setState(() => _favoritesOnly = !_favoritesOnly),
        ),
        const SizedBox(width: 6),
        _headerIconBtn(
          key: const Key('arcade_lang_toggle'),
          icon: Icons.translate_rounded,
          color: const Color(0xFF38BDF8),
          active: false,
          onTap: widget.onToggleLanguage,
        ),
      ],
    );
  }

  Widget _headerIconBtn({
    required Key key,
    required IconData icon,
    required Color color,
    required bool active,
    required VoidCallback onTap,
  }) {
    return InkWell(
      key: key,
      borderRadius: BorderRadius.circular(12),
      onTap: onTap,
      child: Container(
        width: 38,
        height: 38,
        decoration: BoxDecoration(
          color:
              active ? color.withValues(alpha: 0.22) : const Color(0xFF0E162E),
          borderRadius: BorderRadius.circular(12),
          border: Border.all(
            color: active ? color : Colors.white12,
          ),
        ),
        child: Icon(icon, size: 19, color: color),
      ),
    );
  }

  Widget _buildSpotlightCard(ArcadeGameEntry game) {
    final accent = game.accentColor;
    return Padding(
      padding: const EdgeInsets.symmetric(horizontal: 5),
      child: InkWell(
        key: Key('spotlight_${game.id}'),
        borderRadius: BorderRadius.circular(22),
        onTap: () => _launchGame(game),
        child: Container(
          decoration: BoxDecoration(
            borderRadius: BorderRadius.circular(22),
            border:
                Border.all(color: accent.withValues(alpha: 0.7), width: 1.4),
            boxShadow: [
              BoxShadow(
                color: accent.withValues(alpha: 0.25),
                blurRadius: 18,
                offset: const Offset(0, 6),
              ),
            ],
            gradient: LinearGradient(
              begin: Alignment.topLeft,
              end: Alignment.bottomRight,
              colors: [
                accent.withValues(alpha: 0.35),
                const Color(0xFF0B1124),
              ],
            ),
          ),
          clipBehavior: Clip.antiAlias,
          child: Stack(
            fit: StackFit.expand,
            children: [
              if (game.bannerAsset != null)
                Image.asset(
                  game.bannerAsset!,
                  fit: BoxFit.cover,
                ),
              Container(
                decoration: BoxDecoration(
                  gradient: LinearGradient(
                    begin: Alignment.topCenter,
                    end: Alignment.bottomCenter,
                    colors: [
                      Colors.black.withValues(alpha: 0.22),
                      const Color(0xE8050916),
                    ],
                  ),
                ),
              ),
              Padding(
                padding: const EdgeInsets.all(15),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Wrap(
                      spacing: 6,
                      runSpacing: 4,
                      crossAxisAlignment: WrapCrossAlignment.center,
                      children: [
                        Container(
                          padding: const EdgeInsets.symmetric(
                            horizontal: 9,
                            vertical: 4,
                          ),
                          decoration: BoxDecoration(
                            color: accent,
                            borderRadius: BorderRadius.circular(12),
                          ),
                          child: Text(
                            game.isHorizonFlagship
                                ? t('⭐ العنوان الرئيسي 3D', '⭐ FLAGSHIP 3D')
                                : game.isRpg
                                    ? t('⚔️ جديد · RPG', '⚔️ NEW · RPG')
                                    : t('🔥 مميزة', '🔥 FEATURED'),
                            style: const TextStyle(
                              color: Colors.white,
                              fontSize: 10.5,
                              fontWeight: FontWeight.w900,
                            ),
                          ),
                        ),
                        if (game.is3D)
                          Container(
                            padding: const EdgeInsets.symmetric(
                              horizontal: 8,
                              vertical: 3.5,
                            ),
                            decoration: BoxDecoration(
                              color: Colors.black54,
                              borderRadius: BorderRadius.circular(10),
                              border: Border.all(color: Colors.white30),
                            ),
                            child: const Text(
                              '3D · 60 FPS',
                              style: TextStyle(
                                color: Colors.white,
                                fontSize: 10,
                                fontWeight: FontWeight.w800,
                              ),
                            ),
                          ),
                      ],
                    ),
                    const Spacer(),
                    Text(
                      widget.isArabic ? game.nameAr : game.nameEn,
                      style: const TextStyle(
                        color: Colors.white,
                        fontSize: 17.5,
                        fontWeight: FontWeight.w900,
                        shadows: [Shadow(color: Colors.black, blurRadius: 10)],
                      ),
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                    ),
                    const SizedBox(height: 3),
                    Text(
                      widget.isArabic ? game.subtitleAr : game.subtitleEn,
                      style: TextStyle(
                        color: Colors.white.withValues(alpha: 0.84),
                        fontSize: 11.5,
                        fontWeight: FontWeight.w600,
                      ),
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                    ),
                    const SizedBox(height: 9),
                    Row(
                      children: [
                        Container(
                          padding: const EdgeInsets.symmetric(
                            horizontal: 14,
                            vertical: 7,
                          ),
                          decoration: BoxDecoration(
                            gradient: LinearGradient(
                              colors: [accent, const Color(0xFF8B5CF6)],
                            ),
                            borderRadius: BorderRadius.circular(14),
                          ),
                          child: Row(
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              const Icon(
                                Icons.play_arrow_rounded,
                                color: Colors.white,
                                size: 17,
                              ),
                              const SizedBox(width: 4),
                              Text(
                                t('العب الآن', 'PLAY NOW'),
                                style: const TextStyle(
                                  color: Colors.white,
                                  fontSize: 12,
                                  fontWeight: FontWeight.w900,
                                ),
                              ),
                            ],
                          ),
                        ),
                      ],
                    ),
                  ],
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }

  Widget _buildRecentRail() {
    final recentEntries = [
      for (final id in _recentlyPlayed) ..._catalog.where((g) => g.id == id),
    ];
    return Padding(
      padding: const EdgeInsets.fromLTRB(16, 14, 16, 0),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(
            t('⏱️ لُعبت مؤخراً', '⏱️ Recently Played'),
            style: const TextStyle(
              color: Colors.white,
              fontSize: 13.5,
              fontWeight: FontWeight.w800,
            ),
          ),
          const SizedBox(height: 8),
          SizedBox(
            height: 46,
            child: ListView.separated(
              scrollDirection: Axis.horizontal,
              itemCount: recentEntries.length,
              separatorBuilder: (_, __) => const SizedBox(width: 8),
              itemBuilder: (_, idx) {
                final g = recentEntries[idx];
                return InkWell(
                  borderRadius: BorderRadius.circular(14),
                  onTap: () => _launchGame(g),
                  child: Container(
                    padding: const EdgeInsets.symmetric(
                      horizontal: 11,
                      vertical: 8,
                    ),
                    decoration: BoxDecoration(
                      color: const Color(0xFF0E162E),
                      borderRadius: BorderRadius.circular(14),
                      border: Border.all(
                        color: g.accentColor.withValues(alpha: 0.55),
                      ),
                    ),
                    child: Row(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        Icon(g.icon, size: 17, color: g.accentColor),
                        const SizedBox(width: 7),
                        Text(
                          widget.isArabic ? g.nameAr : g.nameEn,
                          style: const TextStyle(
                            color: Colors.white,
                            fontSize: 11.8,
                            fontWeight: FontWeight.w800,
                          ),
                        ),
                      ],
                    ),
                  ),
                );
              },
            ),
          ),
        ],
      ),
    );
  }

  Widget _buildSearchRow() {
    return TextField(
      key: const Key('arcade_search_field'),
      controller: _searchCtrl,
      onChanged: (v) => setState(() => _query = v),
      style: const TextStyle(color: Colors.white, fontSize: 13),
      decoration: InputDecoration(
        hintText: t(
          'ابحث في ${_catalog.length} لعبة (أفق، RPG، فارس، زنزانة، شطرنج، سباق...)',
          'Search ${_catalog.length} games (Horizon, RPG, Knight, Dungeon, Chess...)',
        ),
        hintStyle: const TextStyle(color: Colors.white38, fontSize: 12.5),
        prefixIcon: const Icon(
          Icons.search_rounded,
          color: Color(0xFF38BDF8),
          size: 20,
        ),
        suffixIcon: _query.isNotEmpty
            ? IconButton(
                icon: const Icon(Icons.close_rounded,
                    color: Colors.white54, size: 18),
                onPressed: () {
                  _searchCtrl.clear();
                  setState(() => _query = '');
                },
              )
            : null,
        filled: true,
        fillColor: const Color(0xFF0D1428),
        isDense: true,
        contentPadding:
            const EdgeInsets.symmetric(horizontal: 14, vertical: 11),
        border: OutlineInputBorder(
          borderRadius: BorderRadius.circular(16),
          borderSide: const BorderSide(color: Color(0xFF1E293B)),
        ),
        enabledBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(16),
          borderSide: const BorderSide(color: Color(0xFF1E293B)),
        ),
        focusedBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(16),
          borderSide: const BorderSide(color: Color(0xFF06B6D4), width: 1.4),
        ),
      ),
    );
  }

  Widget _buildGameCard(ArcadeGameEntry game) {
    final accent = game.accentColor;
    final fav = _favorites.contains(game.id);

    return InkWell(
      key: Key('game_card_${game.id}'),
      borderRadius: BorderRadius.circular(18),
      onTap: () => _launchGame(game),
      child: Container(
        decoration: BoxDecoration(
          color: const Color(0xFF0B1226),
          borderRadius: BorderRadius.circular(18),
          border: Border.all(
            color: accent.withValues(alpha: 0.42),
            width: 1.15,
          ),
          boxShadow: [
            BoxShadow(
              color: accent.withValues(alpha: 0.14),
              blurRadius: 12,
              offset: const Offset(0, 4),
            ),
          ],
        ),
        clipBehavior: Clip.antiAlias,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            // Visual Cover Header
            Expanded(
              flex: 42,
              child: Stack(
                fit: StackFit.expand,
                children: [
                  if (game.bannerAsset != null)
                    Image.asset(game.bannerAsset!, fit: BoxFit.cover)
                  else
                    Container(
                      decoration: BoxDecoration(
                        gradient: LinearGradient(
                          begin: Alignment.topLeft,
                          end: Alignment.bottomRight,
                          colors: [
                            accent.withValues(alpha: 0.5),
                            const Color(0xFF0F172A),
                          ],
                        ),
                      ),
                    ),
                  Container(
                    color: Colors.black.withValues(
                      alpha: game.bannerAsset != null ? 0.28 : 0.12,
                    ),
                  ),
                  if (game.bannerAsset == null)
                    Center(
                      child: Container(
                        width: 48,
                        height: 48,
                        decoration: BoxDecoration(
                          color: Colors.black.withValues(alpha: 0.36),
                          shape: BoxShape.circle,
                          border: Border.all(
                            color: accent.withValues(alpha: 0.8),
                            width: 1.4,
                          ),
                          boxShadow: [
                            BoxShadow(
                              color: accent.withValues(alpha: 0.45),
                              blurRadius: 16,
                            ),
                          ],
                        ),
                        child: Icon(game.icon, color: Colors.white, size: 24),
                      ),
                    ),
                  // Badges row
                  Positioned(
                    top: 7,
                    left: 7,
                    right: 7,
                    child: Row(
                      children: [
                        if (game.isRpg)
                          _miniBadge('RPG', const Color(0xFFF59E0B))
                        else if (game.is3D)
                          _miniBadge('3D', const Color(0xFF06B6D4))
                        else
                          _miniBadge(
                            game.stagesCount > 0
                                ? t('${game.stagesCount} مراحل',
                                    '${game.stagesCount} STG')
                                : '60 FPS',
                            accent,
                          ),
                        if (game.isRpg && game.is3D) ...[
                          const SizedBox(width: 4),
                          _miniBadge('3D', const Color(0xFF06B6D4)),
                        ],
                        const Spacer(),
                        GestureDetector(
                          onTap: () => _toggleFavorite(game.id),
                          child: Container(
                            padding: const EdgeInsets.all(4.5),
                            decoration: const BoxDecoration(
                              color: Color(0xAA060B18),
                              shape: BoxShape.circle,
                            ),
                            child: Icon(
                              fav
                                  ? Icons.favorite_rounded
                                  : Icons.favorite_border_rounded,
                              size: 14,
                              color: fav
                                  ? const Color(0xFFEC4899)
                                  : Colors.white70,
                            ),
                          ),
                        ),
                      ],
                    ),
                  ),
                ],
              ),
            ),

            // Details & Play CTA
            Expanded(
              flex: 58,
              child: Padding(
                padding: const EdgeInsets.fromLTRB(10, 8, 10, 9),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      widget.isArabic ? game.nameAr : game.nameEn,
                      style: const TextStyle(
                        color: Colors.white,
                        fontSize: 12.6,
                        fontWeight: FontWeight.w900,
                        height: 1.2,
                      ),
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                    ),
                    const SizedBox(height: 4),
                    Expanded(
                      child: Text(
                        widget.isArabic ? game.subtitleAr : game.subtitleEn,
                        style: TextStyle(
                          color: Colors.white.withValues(alpha: 0.65),
                          fontSize: 10.4,
                          height: 1.25,
                        ),
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                      ),
                    ),
                    const SizedBox(height: 6),
                    Container(
                      width: double.infinity,
                      padding: const EdgeInsets.symmetric(vertical: 6),
                      decoration: BoxDecoration(
                        gradient: LinearGradient(
                          colors: [
                            accent.withValues(alpha: 0.92),
                            accent.withValues(alpha: 0.62),
                          ],
                        ),
                        borderRadius: BorderRadius.circular(11),
                      ),
                      child: Row(
                        mainAxisAlignment: MainAxisAlignment.center,
                        children: [
                          const Icon(
                            Icons.play_arrow_rounded,
                            color: Colors.white,
                            size: 16,
                          ),
                          const SizedBox(width: 3),
                          Text(
                            t('العب', 'Play'),
                            style: const TextStyle(
                              color: Colors.white,
                              fontSize: 11.5,
                              fontWeight: FontWeight.w900,
                            ),
                          ),
                        ],
                      ),
                    ),
                  ],
                ),
              ),
            ),
          ],
        ),
      ),
    );
  }

  Widget _miniBadge(String text, Color color) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 6.5, vertical: 2.5),
      decoration: BoxDecoration(
        color: color.withValues(alpha: 0.88),
        borderRadius: BorderRadius.circular(8),
      ),
      child: Text(
        text,
        style: const TextStyle(
          color: Colors.white,
          fontSize: 9.5,
          fontWeight: FontWeight.w900,
        ),
      ),
    );
  }
}

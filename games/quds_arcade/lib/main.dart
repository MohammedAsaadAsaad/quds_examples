/// Entry point for **Quds Arcade** (`أركيد قدس`) — Unified Gaming Hub
/// bringing together Quds Horizon 3D, 5 brand-new playable RPG games, and
/// all 72+ Quds Studio 2D & 3D games in a high-craft neon gaming UI.
library;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import 'arcade_home_page.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  SystemChrome.setSystemUIOverlayStyle(
    const SystemUiOverlayStyle(
      statusBarColor: Colors.transparent,
      statusBarIconBrightness: Brightness.light,
      systemNavigationBarColor: Color(0xFF050814),
      systemNavigationBarIconBrightness: Brightness.light,
    ),
  );
  runApp(const QudsArcadeApp());
}

class QudsArcadeApp extends StatefulWidget {
  const QudsArcadeApp({super.key, this.initialArabic = true});

  final bool initialArabic;

  @override
  State<QudsArcadeApp> createState() => _QudsArcadeAppState();
}

class _QudsArcadeAppState extends State<QudsArcadeApp> {
  late bool _isArabic = widget.initialArabic;

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: _isArabic ? 'أركيد قدس · Quds Arcade' : 'Quds Arcade',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        brightness: Brightness.dark,
        useMaterial3: true,
        fontFamily: 'Cairo',
        scaffoldBackgroundColor: const Color(0xFF050814),
        colorScheme: const ColorScheme.dark(
          primary: Color(0xFF06B6D4),
          secondary: Color(0xFFF59E0B),
          surface: Color(0xFF0B1226),
        ),
      ),
      home: QudsArcadeHomePage(
        isArabic: _isArabic,
        onToggleLanguage: () => setState(() => _isArabic = !_isArabic),
      ),
    );
  }
}

# 🎮 أركيد قدس · Quds Arcade (100% Quds 1.2)

تطبيق ألعاب شامل مكتوب **بالكامل بلغة قدس (Quds 1.2)** داخل `lib/*.quds` ويُترجم مباشرة عبر `quds build --package .` إلى Flutter/Dart، ويجمع أكثر من **78 لعبة** في واجهة Console حديثة من 4 تبويبات مع **محرر أكواد ومتصفح ملفات (Quds Studio IDE)** مدمج لكل لعبة!

## المزايا الرئيسية
- **100% كود مصدر بلغة قدس (`lib/*.quds`)**:
  - `lib/main.quds` — نقطة الدخول والسمة واللغات (العربية / الإنجليزية).
  - `lib/arcade_home_page.quds` — واجهة 4 تبويبات: **الرئيسية (Discover)**، **عالم RPG**، **المكتبة (Library)**، و**محرر الكود (Code Studio)**.
  - `lib/game_detail_sheet.quds` — نافذة تفاصيل اللعبة، التحكم، المفضلة، التشغيل المباشر أو فتح الكود.
  - `lib/arcade_code_editor_page.quds` — محرر أكواد `QudsCodeEditorView` مدمج مع تلوين syntax، تشخيص أخطاء فوري، إكمال تلقائي، تنسيق، متصفح ملفات (`.quds` / `.json` / `.obj`) وتشغيل فوري بعد التعديل!
  - `lib/horizon_launcher_page.quds` — مشغّل **أفق القدس 3D** المدمج مع دعم تعديل ملفات `.quds` و`.obj` وتشغيلها فوراً.
  - `lib/arcade_catalog.quds` — فهرس موحّد لـ **78+ لعبة** مصنّفة (RPG، عالم 3D، أكشن وفضاء، سباق ومنصات، فيزياء ودفاع، ألغاز ومنطق، طاولة وذكاء، أركيد وسرعة).
  - `lib/rpg_games_pack.quds` — 5 ألعاب **RPG** متعددة الملفات عالية التفاصيل بأغلفة 16:9 مخصّصة، قصص من 5 فصول، أشرطة حياة فوق الأعداء، أرقام ضرر، حدادة وترقية أسلحة، وزعماء.

## البناء والاختبار
تُترجم جميع ملفات `lib/*.quds` تلقائياً إلى المجلد المخفي `.dart_tool/quds/out/` دون إنشاء أي ملفات `.dart` داخل `lib/`:

```bash
# ترجمة ملفات لغة قدس إلى .dart_tool/quds/out/
quds build

# فحص وتشغيل الاختبارات
flutter analyze
flutter test

# بناء تطبيق أندرويد ARM64 مباشرة من lib/main.quds
quds build apk --release --target-platform android-arm64
```

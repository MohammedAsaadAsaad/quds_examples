# 💼 نبض الأعمال — Quds Pulse Desk (`.qapp`)

مثال عملي كامل لحزمة **`.qapp` متعددة الشاشات ومتجاوبة (Responsive)** مبنية 100% بلغة **قدس (`quds:ui`)** بأيقونة PNG مدمجة وتوقيع رقمي `Ed25519`، تعمل **بنفس الملف الواحد (~30 KB)** على الجوال والديسكتوب:

## الشاشات الأربعة + التجاوب الحقيقي
1. **لوحة القيادة (`dashboard`)**: 4 مؤشرات KPI تتحول تلقائياً من شبكة `2×2` على الجوال إلى صف أفقي `4` أعمدة على الديسكتوب، مع أشرطة إنجاز واختصارات سريعة.
2. **إدارة المهام (`tasks`)**:
   - **على الجوال (`< 740px`)**: شريط تنقل سفلي + قائمة مهام + انتقال لشاشة **تفاصيل المهمة** مع زر عودة.
   - **على الديسكتوب (`>= 740px`)**: شريط تنقل جانبي دائم (`Sidebar Rail`) + **عرض منقسم (Master-Detail Split View)** يعرض القائمة وتفاصيل المهمة المحددة جنباً إلى جنب + نافذة منبثقة (`ui.dialog`) لإضافة مهمة جديدة.
3. **المحفظة والميزانية (`finance`)**: حلقة تقدم دائرية تفاعلية للهدف المالي + أزرار إضافة إيراد/مصروف + شريط تمرير لضبط الهدف.
4. **الإعدادات وفحص النظام (`settings`)**: تبديل فوري للغة (`AR / EN` مع `RTL`) + قراءة حية لأبعاد الشاشة الحالية ووضع التجاوب ومعلومات الحزمة (`QAPP1 · Ed25519 · minRuntime >= 1.2.0`).

## التشغيل على البيئتين

### 1) الجوال (Android — Quds Player v1.1+)
- افتح ملف `quds_pulse_desk.qapp` مباشرة عبر **Quds Player** (أو اضغط **«تثبيت .qapp»**)، أو شغّله مباشرة من المكتبة المدمجة، ويمكنك تثبيت أيقونته على الشاشة الرئيسية للهاتف.

### 2) الديسكتوب (Windows / Linux / macOS)
```bash
# التشغيل بالواجهة الرسومية المتجاوبة عبر Quds Player Desktop:
cd quds_lang/runtime/quds_player
flutter run

# أو فحص وتشغيل الحزمة مباشرة عبر Desktop CLI Runtime:
quds app inspect qapp_packages/quds_pulse_desk/dist/quds_pulse_desk.qapp
quds run qapp_packages/quds_pulse_desk/dist/quds_pulse_desk.qapp
quds app install qapp_packages/quds_pulse_desk/dist/quds_pulse_desk.qapp
```

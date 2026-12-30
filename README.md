# Quds Examples — أمثلة وتطبيقات لغة قدس

المستودع الرسمي المصنّف لجميع التطبيقات والألعاب والأدوات والمواقع المبنية بلغة **[قدس (Quds Language)](https://github.com/MohammedAsaadAsaad/quds_lang)**.

---

## التصنيفات والأقسام / Categories

### ⚡ تطبيقات قدس الأصيلة (`native/`) — ملفات تنفيذية مباشرة مع Tree Shaking
| التصنيف | التطبيق | الوصف | الحجم |
|---|---|---|---|
| **أنظمة التشغيل** | [`native/os/quds_os`](native/os/quds_os) | **QudsOS 0.1** — نظام تشغيل رسومي حقيقي **x86_64** (`--freestanding`، صفر `libc`) مع **تعدد مهام استباقي `100 Hz IRQ0`**، شاشة `1024×768×32bpp`، سائق لوحة مفاتيح وفأرة `PS/2`، وطرفية تفاعلية قابلة للإقلاع عبر `GRUB2 ISO` | **84 KB** (`ELF64`) |
| **أدوات النظام** | [`native/system/task_manager`](native/system/task_manager) | **مدير المهام (Quds Task Manager)** — تطبيق رسومي متكامل بـ 6 تبويبات (العمليات، الأداء الحي، سجل التطبيقات، تطبيقات البدء، المستخدمون، التفاصيل) على Linux و Windows بذاكرة **5.7 MB** وزمن إقلاع **16–30 ms** | **179 KB** (Linux) / **358 KB** (Win64) |
| **سطح المكتب** | [`native/desktop/gui_studio`](native/desktop/gui_studio) | **Quds Studio GUI** — تطبيق رسومي أصيل متعدد المنصات (X11 / Win32 / Cocoa) بدون SDK خارجي | **55 KB** (Linux) / **138 KB** (Win64) |
| **الشبكات** | [`native/network/http_server`](native/network/http_server) | **خادم HTTP/1.1 متعدد الخيوط** فوق `std/net` مع استيراد حزمة `quds_kit` | **47 KB** |
| **سطر الأوامر** | [`native/cli/cli_analyzer`](native/cli/cli_analyzer) | **محلل ملفات فائق السرعة** مع استيراد حزم خارجية وتفعيل Tree Shaking | **27 KB** |
| **الحزم** | [`native/packages/quds_kit`](native/packages/quds_kit) | حزمة قدس قابلة لإعادة الاستخدام (`hash`, `http`, `text`) مع `pub` و `quds.toml` | حزمة مصدرية |

---

### 🎮 الألعاب (`games/`)
| التطبيق | الوصف | التقنيات |
|---|---|---|
| [`games/quds_arcade`](games/quds_arcade) | **أركيد قدس (Quds Arcade)** — تطبيق شامل يجمع **أفق القدس 3D** + قسم **ألعاب تقمّص الأدوار (RPG)** + **جميع ألعاب الاستوديو (77+ لعبة)** مصنّفة ومقسّمة بواجهة ألعاب احترافية | `quds_game_flutter`, `quds:engine3d`, `quds:viz`, `quds:physics`, `quds:audio` |
| [`games/quds_horizon_3d`](games/quds_horizon_3d) | **أفق القدس 3D (Quds Horizon 3D)** — لعبة طيران 3D بحملة قصة من 5 فصول، نيترو فيزيائي وخطوط سرعة، 6 أوضاع كاميرا، 4 مجسمات `.obj` حقيقية، وتحديثات CodePush حية | `quds_game_flutter`, `quds:engine3d`, `quds:ui`, `QudsCodePush` |

### 💼 الأعمال والمالية (`business/`)
| التطبيق | الوصف |
|---|---|
| [`business/quds_invoices`](business/quds_invoices) | نظام فواتير ومخزون وتقارير أعمال ثنائي اللغة يعمل بدون إنترنت (`sqlite_plus` + `quds_reports`) |
| [`business/quds_ledger`](business/quds_ledger) | مكتبة دفتر محاسبة متعدد العملات بحسابات كسرية دقيقة بلغة قدس |
| [`business/budget_ledger`](business/budget_ledger) | تطبيق Flutter لإدارة الميزانية متعددة العملات مبني فوق `quds_ledger` |

### 🎓 التعليم (`education/`)
| التطبيق | الوصف |
|---|---|
| [`education/quds_academy`](education/quds_academy) | أكاديمية قدس التفاعلية لتعلّم لغة قدس بالعربية والإنجليزية مع تمارين فورية |

### 📦 حزم `.qapp` التنفيذية متعددة الشاشات ومتجاوبة (`qapp_packages/`)
| الحزمة | الحجم | الوصف |
|---|---|---|
| [`qapp_packages/quds_pulse_desk`](qapp_packages/quds_pulse_desk) | **~41 KB** | **نبض الأعمال (Quds Pulse Desk)** — حزمة `.qapp` موقّعة بـ `Ed25519` بأيقونة PNG مدمجة و**4 شاشات متجاوبة** (تتحول تلقائياً بين شريط الجوال السفلي وقائمة الديسكتوب الجانبية المنقسمة)، تعمل على **Quds Player** (جوال + ديسكتوب) و**Desktop CLI Runtime** (`quds run`). |

### 🛠️ أدوات المطوّرين وبيئة التشغيل (في مستودع اللغة [`quds_lang`](https://github.com/MohammedAsaadAsaad/quds_lang))
جميع أدوات التطوير وبيئة التشغيل التنفيذية (Runtime) أدوات أصيلة للغة وتوجد مباشرة داخل مستودع **[`quds_lang`](https://github.com/MohammedAsaadAsaad/quds_lang)**:
- **Quds Player (Runtime لحزم `.qapp`)**: [`quds_lang/runtime/quds_player`](https://github.com/MohammedAsaadAsaad/quds_lang/tree/main/runtime/quds_player)
- **Quds IDE (بيئة التطوير المستقلة)**: [`quds_lang/tools/quds_ide`](https://github.com/MohammedAsaadAsaad/quds_lang/tree/main/tools/quds_ide)
- **Quds Studio (الاستوديو العلمي والتفاعلي)**: [`quds_lang/tools/quds_studio`](https://github.com/MohammedAsaadAsaad/quds_lang/tree/main/tools/quds_studio)
- **Quds Web Control**: [`quds_lang/tools/quds_control`](https://github.com/MohammedAsaadAsaad/quds_lang/tree/main/tools/quds_control)

### 🌐 تطبيقات الويب (`web/`)
| التطبيق | الوصف |
|---|---|
| [`web/quds_med_portal`](web/quds_med_portal) | بوابة طبية متكاملة بـ Quds Web تجمع C FFI و`package:crypto` و`quds_framework_kit` |
| [`web/quds_rest_api`](web/quds_rest_api) | خادم REST API صافي بـ Quds Web مع ETag وCORS واختبارات HTTP |
| [`web/quds_framework_kit`](web/quds_framework_kit) | حزمة إطار عمل ويب قابلة لإعادة الاستخدام لمشاريع Quds Web |

### 🌱 البدايات والأساسيات (`starter/`)
| التطبيق | الوصف |
|---|---|
| [`starter/hello_world`](starter/hello_world) | أول تطبيق Flutter مكتوب بلغة قدس |
| [`starter/calculator`](starter/calculator) | آلة حاسبة عملية بتصميم نظيف مكتوبة بلغة قدس |

---

## التشغيل السريع / Quick Start

كل تطبيق في هذا المستودع مستقل تماماً ويعتمد تلقائياً على أحدث إصدار من [`quds_lang`](https://github.com/MohammedAsaadAsaad/quds_lang):

```bash
cd games/quds_horizon_3d
flutter pub get
flutter run
```

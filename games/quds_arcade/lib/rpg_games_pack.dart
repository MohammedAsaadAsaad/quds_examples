/// Five Handcrafted, Full-Featured Playable RPG Games written 100% in Quds
/// for **Quds Arcade** (`⚔️ ألعاب تقمّص الأدوار RPG`):
/// 1. Quds Knight 3D: Blade of Dawn (`quds:engine3d` + `s.cameraRig` 3D Action RPG)
/// 2. Crystal Dungeon Crawler RPG (5-Floor Top-Down Dungeon & Loot RPG)
/// 3. Chronicles of Legends RPG (5-Boss Classic Turn-Based Tactical RPG)
/// 4. Sky Guardian: Citadel Quest RPG (Aerial Fantasy Action RPG with Level-Up Spells)
/// 5. Cyber Neon Quest RPG (Cyberpunk Action RPG with Katana, Hack & Overclock)
library;

import 'package:flutter/material.dart';
import 'package:quds/interpreter.dart';
import 'package:quds_studio/project_templates.dart';

/// All 5 handcrafted RPG games created for Quds Arcade's dedicated RPG category.
List<StudioProjectTemplate> get rpgGameTemplates => [
      StudioProjectTemplate(
        id: 'rpg_quds_knight_3d',
        nameAr: '⚔️ فارس القدس 3D: نهضة السيف',
        nameEn: '⚔️ Quds Knight 3D: Blade of Dawn',
        subtitleAr:
            'لعبة RPG ثلاثية الأبعاد · ساحة القلعة، سيف النور، مهارة الانفجار الشمسي، ترقية المستوى والزعيم، و4 كاميرات!',
        subtitleEn:
            'True 3D Action RPG · Citadel arena, glowing sword slash, Solar Nova, XP leveling, Boss & 4 camera modes!',
        icon: Icons.shield_rounded,
        accentColor: const Color(0xFFF59E0B),
        section: WorkspaceSection.gamesHub,
        gameGenre: GameGenre.games3d,
        stagesCount: 5,
        builder: _buildQudsKnight3dRpg,
      ),
      StudioProjectTemplate(
        id: 'rpg_crystal_dungeon',
        nameAr: '🏰 زنزانة الكريستال RPG',
        nameEn: '🏰 Crystal Dungeon RPG',
        subtitleAr:
            'تقمّص أدوار واستكشاف زنزانات من 5 طوابق · صناديق كنوز، كرة نار، اندفاع، جرعات شفاء، وزعيم الكريستال!',
        subtitleEn:
            '5-floor dungeon crawler RPG · Treasure chests, Fireball spell, Dash Strike, potions & Crystal Lich Boss!',
        icon: Icons.castle_rounded,
        accentColor: const Color(0xFFA855F7),
        section: WorkspaceSection.gamesHub,
        gameGenre: GameGenre.actionSpace,
        stagesCount: 5,
        builder: _buildCrystalDungeonRpg,
      ),
      StudioProjectTemplate(
        id: 'rpg_chronicles_turn',
        nameAr: '📜 سجلات الأساطير RPG (قتال تكتيكي)',
        nameEn: '📜 Chronicles of Legends (Turn-Based RPG)',
        subtitleAr:
            'RPG كلاسيكية بنظام الأدوار · سيف، لهب العنقاء، درع النور، الضربة القاضية، تطوير العتاد بالذهب، و5 زعماء!',
        subtitleEn:
            'Classic Turn-Based RPG · Slash, Phoenix Fire, Holy Guard, Limit Break, Gold weapon upgrades & 5 Bosses!',
        icon: Icons.auto_stories_rounded,
        accentColor: const Color(0xFFEC4899),
        section: WorkspaceSection.gamesHub,
        gameGenre: GameGenre.boardStrategy,
        stagesCount: 5,
        builder: _buildChroniclesTurnRpg,
      ),
      StudioProjectTemplate(
        id: 'rpg_sky_guardian',
        nameAr: '🪽 حارس السماء RPG: قلعة السحاب',
        nameEn: '🪽 Sky Guardian RPG: Citadel Quest',
        subtitleAr:
            'مغامرة RPG سحرية فوق الجزر الطائرة · تطوير طلقات المانا مع المستوى، عاصفة النجوم، وعملاق السماء!',
        subtitleEn:
            'Aerial fantasy RPG · Upgradeable arcane bolts via XP levels, Starlight Storm spell & Sky Titan Boss!',
        icon: Icons.auto_awesome_rounded,
        accentColor: const Color(0xFF06B6D4),
        section: WorkspaceSection.gamesHub,
        gameGenre: GameGenre.actionSpace,
        stagesCount: 5,
        builder: _buildSkyGuardianRpg,
      ),
      StudioProjectTemplate(
        id: 'rpg_cyber_neon_quest',
        nameAr: '🤖 أسطورة النيون السيبراني RPG',
        nameEn: '🤖 Cyber Neon Quest RPG',
        subtitleAr:
            'RPG سايبربانك نيون · سيف كاتانا البلازما، اختراق EMP، إصلاح نانو، تطوير السلاح بالرصيد، و5 أحياء!',
        subtitleEn:
            'Cyberpunk Action RPG · Plasma Katana, EMP Hack, Nano-Repair, weapon Overclock upgrades & Mech Boss!',
        icon: Icons.memory_rounded,
        accentColor: const Color(0xFF10B981),
        section: WorkspaceSection.gamesHub,
        gameGenre: GameGenre.actionSpace,
        stagesCount: 5,
        builder: _buildCyberNeonQuestRpg,
      ),
    ];

// ============================================================================
// 1. QUDS KNIGHT 3D: BLADE OF DAWN (True 3D Action RPG via quds:engine3d)
// ============================================================================

QudsWorkspace _buildQudsKnight3dRpg() {
  final ws = QudsWorkspace(name: 'Quds Knight 3D RPG');
  ws.writeFile('assets/rpg_stats.json', '''{
  "title": "فارس القدس 3D: نهضة السيف",
  "genre": "3D Action RPG",
  "chapters": 5,
  "maxLevel": 5
}''');
  ws.writeFile('main.quds', r'''
# ⚔️ فارس القدس 3D: نهضة السيف — 3D Action RPG
use quds:engine3d as e3d
use quds:physics as phys
use quds:audio as audio
use dart:math as math

clk = e3d.animate(fps: 60)
ptr = e3d.pointer()

st = e3d.store(
  hx: 0.0, hz: 0.0, facing: 0.0,
  hp: 120.0, maxHp: 120.0, mp: 100.0, maxMp: 100.0,
  lv: 1, xp: 0, xpNext: 60, atk: 24.0, gold: 0, potions: 3,
  quest: 1, kills: 0, slashT: 0.0, novaT: 0.0, hitT: 0.0,
  camIdx: 0, over: false, won: false,
  ex: [-7.0, 7.5, -5.5, 6.0],
  ez: [8.5, 9.5, -6.0, 12.0],
  ehp: [45.0, 45.0, 50.0, 55.0],
  bossHp: 260.0, bossX: 0.0, bossZ: 11.0,
  orbX: 3.5, orbZ: 4.0,
  msg: "حرّك الفارس بإصبعك واضغط ⚔️ ضربة السيف أو 🔥 انفجار شمسي!"
)

@e3d.on("slash", caption: "⚔️ ضربة السيف")
onSlash():
  if not st.over and not st.won:
    st.slashT = 0.34
    audio.sfx("laser")
    var dmg = st.atk + st.lv * 7.0
    var hitAny = false
    for i in 0..3:
      if st.ehp[i] > 0.0:
        dx = st.ex[i] - st.hx
        dz = st.ez[i] - st.hz
        d = math.sqrt(dx * dx + dz * dz)
        if d < 5.6:
          st.ehp[i] = math.max(0.0, st.ehp[i] - dmg)
          hitAny = true
          if st.ehp[i] <= 0.0:
            st.kills += 1
            st.xp += 28
            st.gold += 35
            audio.sfx("coin")
            ang = (clk.frame + i * 2) * 1.3
            st.ex[i] = math.cos(ang) * 10.5
            st.ez[i] = math.sin(ang) * 10.5
            st.ehp[i] = 45.0 + st.quest * 14.0
    if st.quest == 5 and st.bossHp > 0.0:
      bdx = st.bossX - st.hx
      bdz = st.bossZ - st.hz
      if math.sqrt(bdx * bdx + bdz * bdz) < 6.8:
        st.bossHp = math.max(0.0, st.bossHp - dmg * 1.15)
        hitAny = true
        if st.bossHp <= 0.0:
          st.won = true
          st.gold += 300
          st.msg = "🏆 انتصر فارس القدس على حارس الظلام وتحرّرت القلعة!"
          audio.sfx("win")
    if hitAny:
      st.msg = "⚔️ ضربة سيف النور! ضرر -{dmg.toInt()}"

@e3d.on("nova", caption: "🔥 انفجار شمسي (30 MP)")
onNova():
  if not st.over and not st.won and st.mp >= 30.0:
    st.mp -= 30.0
    st.novaT = 0.65
    audio.sfx("explosion")
    var dmg = (st.atk + st.lv * 10.0) * 1.65
    for i in 0..3:
      dx = st.ex[i] - st.hx
      dz = st.ez[i] - st.hz
      if math.sqrt(dx * dx + dz * dz) < 9.5:
        st.ehp[i] = math.max(0.0, st.ehp[i] - dmg)
        if st.ehp[i] <= 0.0:
          st.kills += 1
          st.xp += 32
          st.gold += 40
          ang = (clk.frame + i * 3) * 1.7
          st.ex[i] = math.cos(ang) * 10.5
          st.ez[i] = math.sin(ang) * 10.5
          st.ehp[i] = 45.0 + st.quest * 14.0
    if st.quest == 5 and st.bossHp > 0.0:
      bdx = st.bossX - st.hx
      bdz = st.bossZ - st.hz
      if math.sqrt(bdx * bdx + bdz * bdz) < 10.5:
        st.bossHp = math.max(0.0, st.bossHp - dmg)
        if st.bossHp <= 0.0:
          st.won = true
          st.gold += 300
          st.msg = "🏆 الانفجار الشمسي قضى على حارس الظلام! نصر أسطوري!"
          audio.sfx("win")
    st.msg = "🔥 انفجار شمسي مدمّر في الساحة!"

@e3d.on("heal", caption: "🧪 جرعة شفاء")
onHeal():
  if not st.over and not st.won and st.potions > 0 and st.hp < st.maxHp:
    st.potions -= 1
    st.hp = math.min(st.maxHp, st.hp + 55.0)
    st.mp = math.min(st.maxMp, st.mp + 25.0)
    st.msg = "🧪 استعادة +55 حياة و+25 مانا! (متبقي {st.potions})"
    audio.sfx("powerup")

@e3d.on("cam", caption: "🎥 تبديل الكاميرا")
onCam():
  st.camIdx = (st.camIdx + 1) % 4
  audio.sfx("coin")

@e3d.on("reset", caption: "🔄 مغامرة جديدة")
onReset():
  st.reset()
  audio.sfx("powerup")

if not st.over and not st.won:
  if st.slashT > 0.0:
    st.slashT = math.max(0.0, st.slashT - clk.dt)
  if st.novaT > 0.0:
    st.novaT = math.max(0.0, st.novaT - clk.dt)
  if st.hitT > 0.0:
    st.hitT = math.max(0.0, st.hitT - clk.dt)

  # Passive Mana regen
  st.mp = math.min(st.maxMp, st.mp + clk.dt * 6.5)

  # Hero 3D arena movement via touch/gamepad
  if ptr.down:
    tx = phys.clamp(ptr.x * 11.5, -11.0, 11.0)
    tz = phys.clamp(-ptr.y * 11.5, -11.0, 11.0)
    dx = tx - st.hx
    dz = tz - st.hz
    dist = math.sqrt(dx * dx + dz * dz)
    if dist > 0.35:
      spd = 8.5 + st.lv * 0.6
      st.hx = phys.clamp(st.hx + (dx / dist) * spd * clk.dt, -11.5, 11.5)
      st.hz = phys.clamp(st.hz + (dz / dist) * spd * clk.dt, -11.5, 11.5)
      st.facing = math.atan2(dx, dz)

  # Level-up check
  if st.xp >= st.xpNext and st.lv < 5:
    st.xp -= st.xpNext
    st.lv += 1
    st.xpNext = st.lv * 75
    st.maxHp += 25.0
    st.hp = st.maxHp
    st.maxMp += 15.0
    st.mp = st.maxMp
    st.atk += 9.0
    st.potions += 1
    st.msg = "⭐ ترقية المستوى! أصبحت LV {st.lv} (هجوم {st.atk.toInt()} + جرعة شفاء!)"
    audio.sfx("win")

  # Quest progression (5 chapters)
  st.quest = phys.clamp((st.kills / 3.0).floor() + 1.0, 1.0, 5.0).toInt()

  # Collect golden XP orb
  odx = st.orbX - st.hx
  odz = st.orbZ - st.hz
  if math.sqrt(odx * odx + odz * odz) < 2.2:
    st.xp += 22
    st.gold += 20
    st.mp = math.min(st.maxMp, st.mp + 20.0)
    aOrb = clk.time * 2.3 + st.gold
    st.orbX = math.cos(aOrb) * 8.5
    st.orbZ = math.sin(aOrb) * 8.5
    audio.sfx("coin")

  # Enemy pursuit & combat
  for i in 0..3:
    ex = st.ex[i]
    ez = st.ez[i]
    dx = st.hx - ex
    dz = st.hz - ez
    d = math.sqrt(dx * dx + dz * dz)
    if d > 1.4:
      espd = 2.6 + st.quest * 0.42 + (i % 2) * 0.45
      st.ex[i] = ex + (dx / d) * espd * clk.dt
      st.ez[i] = ez + (dz / d) * espd * clk.dt
    else:
      st.hp = math.max(0.0, st.hp - (12.0 + st.quest * 2.5) * clk.dt)
      st.hitT = 0.25
      if st.hp <= 0.0:
        st.over = true
        st.msg = "💀 سقط الفارس في الساحة! اضغط 🔄 مغامرة جديدة"
        audio.sfx("gameover")

  # Chapter 5 Boss AI
  if st.quest == 5 and st.bossHp > 0.0:
    bdx = st.hx - st.bossX
    bdz = st.hz - st.bossZ
    bd = math.sqrt(bdx * bdx + bdz * bdz)
    if bd > 2.2:
      st.bossX += (bdx / bd) * 3.4 * clk.dt
      st.bossZ += (bdz / bd) * 3.4 * clk.dt
    else:
      st.hp = math.max(0.0, st.hp - 22.0 * clk.dt)
      st.hitT = 0.35
      if st.hp <= 0.0:
        st.over = true
        st.msg = "💀 حارس الظلام تغلّب عليك! اضغط 🔄 مغامرة جديدة"
        audio.sfx("gameover")

s = e3d.scene("⚔️ فارس القدس 3D RPG", preset: "sunset_desert")
camModes = ["chase", "action", "topdown", "cinematic"]
s.cameraRig(mode: camModes[st.camIdx], target: [st.hx, 1.3, st.hz], boost: st.novaT, distance: 1.05, smooth: 0.25)

# Citadel arena floor & glowing magic rune ring
s.plane("courtyard", pos: [0.0, 0.0, 0.0], size: [26.0, 26.0], color: "#1E1B2E", gridColor: "#F59E0B", gridStep: 3.2, material: "stone", roughness: 0.82)
s.ring("magicCircle", pos: [0.0, 0.08, 0.0], radius: 6.5, thickness: 0.16, rot: [1.5708, 0.0, clk.time * 0.4], color: "#06B6D4", emissive: 0.65, glow: true, castShadow: false)

# 8 illuminated sandstone citadel pillars
for p in 0..7:
  ang = p * 0.785398
  px = math.cos(ang) * 12.2
  pz = math.sin(ang) * 12.2
  s.cylinder("pillar_{p}", pos: [px, 3.2, pz], radius: 0.75, height: 6.4, color: "#92400E", accent: "#F59E0B", material: "stone")
  s.sphere("torch_{p}", pos: [px, 6.9, pz], radius: 0.48, color: "#FDE047", emissive: 0.95, glow: true, castShadow: false, segments: 8)

# Hero Knight 3D (armored body + golden crown helmet + glowing energy blade)
s.cylinder("knightBody", pos: [st.hx, 1.0, st.hz], radius: 0.55, height: 1.9, color: if st.hitT > 0.0: "#F43F5E" else: "#1D4ED8", accent: "#FBBF24", material: "metal", metallic: 0.75)
s.sphere("knightHelm", pos: [st.hx, 2.25, st.hz], radius: 0.46, color: "#F59E0B", emissive: 0.3, material: "metal", metallic: 0.9, segments: 10)
swordAng = st.facing + (if st.slashT > 0.0: (0.34 - st.slashT) * 12.0 else: 0.4)
swX = st.hx + math.sin(swordAng) * 1.45
swZ = st.hz + math.cos(swordAng) * 1.45
s.box("knightSword", pos: [swX, 1.35, swZ], size: [0.18, 0.22, 2.3], rot: [0.0, swordAng, 0.0], color: "#38BDF8", accent: "#FDE047", emissive: 0.92, glow: true, castShadow: false)

if st.slashT > 0.0:
  s.ring("slashArc", pos: [st.hx, 1.25, st.hz], radius: 3.2 + (0.34 - st.slashT) * 6.0, thickness: 0.22, rot: [1.5708, 0.0, swordAng], color: "#FDE047", emissive: 0.95, glow: true, castShadow: false)
if st.novaT > 0.0:
  s.ring("solarNova", pos: [st.hx, 1.1, st.hz], radius: 2.0 + (0.65 - st.novaT) * 13.5, thickness: 0.35, rot: [1.5708, 0.0, clk.time * 5.0], color: "#F97316", emissive: 0.98, glow: true, castShadow: false)

# Golden XP Crystal Orb
s.sphere("xpOrb", pos: [st.orbX, 1.2 + math.sin(clk.time * 4.0) * 0.35, st.orbZ], radius: 0.55, color: "#34D399", emissive: 0.9, glow: true, segments: 10)

# Shadow Golem enemies
for i in 0..3:
  s.box("enemy_{i}", pos: [st.ex[i], 1.1, st.ez[i]], size: [1.25, 2.1, 1.25], rot: [0.0, clk.time * 1.4 + i, 0.0], color: "#581C87", accent: "#EC4899", emissive: 0.32)
  s.sphere("enemyEye_{i}", pos: [st.ex[i], 1.85, st.ez[i]], radius: 0.32, color: "#F43F5E", emissive: 0.95, glow: true, castShadow: false, segments: 8)

# Chapter 5 Boss: Shadow Warden
if st.quest == 5 and st.bossHp > 0.0:
  s.box("bossBody", pos: [st.bossX, 2.4, st.bossZ], size: [2.8, 4.4, 2.4], rot: [0.0, clk.time * 0.9, 0.0], color: "#1E0533", accent: "#F43F5E", emissive: 0.45)
  s.ring("bossCrown", pos: [st.bossX, 4.9, st.bossZ], radius: 1.9, thickness: 0.25, rot: [1.5708, clk.time * 2.0, 0.0], color: "#EC4899", emissive: 0.95, glow: true)

s.light(pos: [st.hx, 4.5, st.hz], color: "#FBBF24", intensity: 2.2, radius: 18.0)

var bars = [["الحياة HP", st.hp, st.maxHp, "#10B981"], ["المانا MP", st.mp, st.maxMp, "#38BDF8"], ["الخبرة XP", st.xp * 1.0, st.xpNext * 1.0, "#F59E0B"]]
if st.quest == 5 and st.bossHp > 0.0:
  bars = [["الحياة HP", st.hp, st.maxHp, "#10B981"], ["المانا MP", st.mp, st.maxMp, "#38BDF8"], ["الزعيم BOSS", st.bossHp, 260.0, "#EC4899"]]

s.overlay(
  title: "⚔️ فارس القدس LV {st.lv} · فصل {st.quest}/5",
  titleX: 0.96, titleY: 0.06, titleAlign: "right", titleSize: 12.5,
  bars: bars,
  banner: if st.won: "🏆 نصر أسطوري! أتممت حملة فارس القدس 3D!" else if st.over: "💀 انتهت المعركة — اضغط 🔄 مغامرة جديدة" else: null,
  bannerBg: if st.won: "#065F46" else: "#881337",
  hint: st.msg,
  stats: [["المستوى", "LV {st.lv}", "#FDE047"], ["الذهب", "{st.gold} 🪙", "#F59E0B"], ["جرعات", "{st.potions} 🧪", "#34D399"]]
)
s.render()
''');
  return ws;
}

// ============================================================================
// 2. CRYSTAL DUNGEON RPG — 5-Floor Top-Down Dungeon Crawler RPG
// ============================================================================

QudsWorkspace _buildCrystalDungeonRpg() {
  final ws = QudsWorkspace(name: 'Crystal Dungeon RPG');
  ws.writeFile('main.quds', r'''
# 🏰 زنزانة الكريستال RPG — 5-Floor Top-Down Action RPG
use quds:viz as viz
use quds:audio as audio
use dart:math as math

clk = viz.animate(fps: 60)
ptr = viz.pointer()

st = viz.store(
  px: 0.0, py: -3.2,
  hp: 100.0, maxHp: 100.0, mp: 80.0, maxMp: 80.0,
  lv: 1, xp: 0, xpNext: 50, atk: 20.0, gold: 0, potions: 3,
  floor: 1, kills: 0, fireT: 0.0, dashT: 0.0, over: false, won: false,
  ex: [-3.2, 3.2, 0.0], ey: [3.2, 2.6, 4.4], ehp: [40.0, 40.0, 50.0],
  chestX: 3.4, chestY: -2.4, chestOpen: false,
  bossHp: 220.0, bossX: 0.0, bossY: 3.6,
  msg: "اسحب بإصبعك للتنقل في الزنزانة · 🔥 كرة نار · ⚡ اندفاع · 🧪 شفاء"
)

@viz.on("fireball", caption: "🔥 كرة نار (20 MP)")
onFireball():
  if not st.over and not st.won and st.mp >= 20.0:
    st.mp -= 20.0
    st.fireT = 0.45
    audio.sfx("explosion")
    dmg = (st.atk + st.lv * 8.0) * 1.6
    for i in 0..2:
      d = math.sqrt((st.ex[i] - st.px) * (st.ex[i] - st.px) + (st.ey[i] - st.py) * (st.ey[i] - st.py))
      if d < 5.2:
        st.ehp[i] = math.max(0.0, st.ehp[i] - dmg)
        if st.ehp[i] <= 0.0:
          st.kills += 1
          st.xp += 26
          st.gold += 30
          st.ex[i] = (((clk.frame + i * 7) % 7) - 3) * 1.3
          st.ey[i] = 3.8 + (i % 2) * 1.1
          st.ehp[i] = 38.0 + st.floor * 14.0
          audio.sfx("coin")
    if st.floor == 5 and st.bossHp > 0.0:
      bd = math.sqrt((st.bossX - st.px) * (st.bossX - st.px) + (st.bossY - st.py) * (st.bossY - st.py))
      if bd < 6.0:
        st.bossHp = math.max(0.0, st.bossHp - dmg)
        if st.bossHp <= 0.0:
          st.won = true
          st.gold += 250
          st.msg = "🏆 سقط ساحر الكريستال! سيطرت على الزنزانة!"
          audio.sfx("win")
    st.msg = "🔥 انفجار كرة النار! ضرر -{dmg.toInt()}"

@viz.on("dash", caption: "⚡ اندفاع بالسيف")
onDash():
  if not st.over and not st.won:
    st.dashT = 0.35
    audio.sfx("laser")
    dmg = st.atk + st.lv * 6.0
    for i in 0..2:
      d = math.sqrt((st.ex[i] - st.px) * (st.ex[i] - st.px) + (st.ey[i] - st.py) * (st.ey[i] - st.py))
      if d < 3.4:
        st.ehp[i] = math.max(0.0, st.ehp[i] - dmg)
        if st.ehp[i] <= 0.0:
          st.kills += 1
          st.xp += 24
          st.gold += 25
          st.ex[i] = (((clk.frame + i * 5) % 7) - 3) * 1.3
          st.ey[i] = 4.2
          st.ehp[i] = 38.0 + st.floor * 14.0
          audio.sfx("coin")
    if st.floor == 5 and st.bossHp > 0.0:
      bd = math.sqrt((st.bossX - st.px) * (st.bossX - st.px) + (st.bossY - st.py) * (st.bossY - st.py))
      if bd < 4.2:
        st.bossHp = math.max(0.0, st.bossHp - dmg)
        if st.bossHp <= 0.0:
          st.won = true
          st.msg = "🏆 قضيت على زعيم الكريستال!"
          audio.sfx("win")

@viz.on("potion", caption: "🧪 جرعة شفاء")
onPotion():
  if not st.over and not st.won and st.potions > 0:
    st.potions -= 1
    st.hp = math.min(st.maxHp, st.hp + 50.0)
    st.mp = math.min(st.maxMp, st.mp + 30.0)
    st.msg = "🧪 استعادة +50 HP و+30 MP!"
    audio.sfx("powerup")

@viz.on("reset", caption: "🔄 زنزانة جديدة")
onReset():
  st.reset()
  audio.sfx("powerup")

if not st.over and not st.won:
  if st.fireT > 0.0:
    st.fireT = math.max(0.0, st.fireT - clk.dt)
  if st.dashT > 0.0:
    st.dashT = math.max(0.0, st.dashT - clk.dt)
  st.mp = math.min(st.maxMp, st.mp + clk.dt * 7.5)

  if ptr.down:
    tx = math.max(-4.4, math.min(4.4, ptr.x * 5.0))
    ty = math.max(-5.2, math.min(5.2, ptr.y * 6.0))
    dx = tx - st.px
    dy = ty - st.py
    dist = math.sqrt(dx * dx + dy * dy)
    if dist > 0.15:
      spd = if st.dashT > 0.0: 11.0 else: 6.2
      st.px = math.max(-4.5, math.min(4.5, st.px + (dx / dist) * spd * clk.dt))
      st.py = math.max(-5.2, math.min(5.2, st.py + (dy / dist) * spd * clk.dt))

  # Level up
  if st.xp >= st.xpNext and st.lv < 5:
    st.xp -= st.xpNext
    st.lv += 1
    st.xpNext = st.lv * 65
    st.maxHp += 22.0
    st.hp = st.maxHp
    st.atk += 8.0
    st.potions += 1
    st.msg = "⭐ ترقية المستوى! LV {st.lv} · هجوم {st.atk.toInt()}!"
    audio.sfx("win")

  # Floor advancement
  nextFloor = math.min(5, (st.kills / 3.0).floor().toInt() + 1)
  if nextFloor > st.floor:
    st.floor = nextFloor
    st.chestOpen = false
    st.chestX = if st.floor % 2 == 0: -3.4 else: 3.4
    st.chestY = -2.2
    st.msg = "🚪 دخلت الطابق {st.floor}/5 من زنزانة الكريستال!"
    audio.sfx("powerup")

  # Treasure chest
  if not st.chestOpen:
    cd = math.sqrt((st.chestX - st.px) * (st.chestX - st.px) + (st.chestY - st.py) * (st.chestY - st.py))
    if cd < 1.2:
      st.chestOpen = true
      st.gold += 75
      st.potions += 1
      st.xp += 25
      st.msg = "💰 فتحت صندوق الكنز! +75 ذهب + جرعة شفاء!"
      audio.sfx("coin")

  # Monsters
  for i in 0..2:
    dx = st.px - st.ex[i]
    dy = st.py - st.ey[i]
    d = math.sqrt(dx * dx + dy * dy)
    if d > 0.85:
      spd = 1.65 + st.floor * 0.28 + i * 0.18
      st.ex[i] = st.ex[i] + (dx / d) * spd * clk.dt
      st.ey[i] = st.ey[i] + (dy / d) * spd * clk.dt
    else:
      if st.dashT > 0.0:
        st.ehp[i] = math.max(0.0, st.ehp[i] - 35.0 * clk.dt)
      else:
        st.hp = math.max(0.0, st.hp - (12.0 + st.floor * 2.5) * clk.dt)
        if st.hp <= 0.0:
          st.over = true
          st.msg = "💀 سقط البطل في الزنزانة! اضغط 🔄 زنزانة جديدة"
          audio.sfx("gameover")

  if st.floor == 5 and st.bossHp > 0.0:
    st.bossX = math.sin(clk.time * 1.5) * 3.1
    st.bossY = 3.2 + math.cos(clk.time * 1.1) * 0.9
    bd = math.sqrt((st.bossX - st.px) * (st.bossX - st.px) + (st.bossY - st.py) * (st.bossY - st.py))
    if bd < 1.6 and st.dashT <= 0.0:
      st.hp = math.max(0.0, st.hp - 20.0 * clk.dt)
      if st.hp <= 0.0:
        st.over = true
        audio.sfx("gameover")

sc = viz.scene("🏰 زنزانة الكريستال RPG", xMin: -5.4, xMax: 5.4, yMin: -6.4, yMax: 6.4, background: "#0B0718")
sc.polygon("floor", [[-4.9, -5.6], [4.9, -5.6], [4.9, 5.6], [-4.9, 5.6]], stroke: "#7C3AED", fill: "#130D28", closed: true)
for g in -4..4:
  sc.segment("gx_{g}", [g * 1.0, -5.5], [g * 1.0, 5.5], color: "#2E106544")
  sc.segment("gy_{g}", [-4.8, g * 1.2], [4.8, g * 1.2], color: "#2E106544")

# Glowing torches in 4 corners
sc.circle("t1", [-4.3, 4.9], 0.35, stroke: "#F59E0B", fill: "#FDE047")
sc.circle("t2", [4.3, 4.9], 0.35, stroke: "#F59E0B", fill: "#FDE047")
sc.circle("t3", [-4.3, -4.9], 0.35, stroke: "#F59E0B", fill: "#FDE047")
sc.circle("t4", [4.3, -4.9], 0.35, stroke: "#F59E0B", fill: "#FDE047")

# Treasure chest
if not st.chestOpen:
  sc.polygon("chest", [[st.chestX - 0.45, st.chestY - 0.35], [st.chestX + 0.45, st.chestY - 0.35], [st.chestX + 0.45, st.chestY + 0.35], [st.chestX - 0.45, st.chestY + 0.35]], stroke: "#FDE047", fill: "#D97706", closed: true)
  sc.label("chestIcon", [st.chestX - 0.25, st.chestY], "💰", color: "#FFFFFF")

# Hero
if st.fireT > 0.0:
  sc.circle("fireRing", [st.px, st.py], 1.5 + (0.45 - st.fireT) * 7.5, stroke: "#F97316", fill: "#F9731633")
if st.dashT > 0.0:
  sc.circle("dashRing", [st.px, st.py], 1.45, stroke: "#38BDF8", fill: "#38BDF833")
sc.circle("heroGlow", [st.px, st.py], 0.72, stroke: "#00000000", fill: "#38BDF833")
sc.circle("hero", [st.px, st.py], 0.48, stroke: "#FDE047", fill: "#2563EB")
sc.label("heroLbl", [st.px - 0.25, st.py], "⚔️", color: "#FFFFFF")

# Enemies
for i in 0..2:
  sc.circle("en_{i}", [st.ex[i], st.ey[i]], 0.46, stroke: "#F43F5E", fill: "#7E22CE")
  sc.label("enIcon_{i}", [st.ex[i] - 0.25, st.ey[i]], "👾", color: "#FFFFFF")

# Boss
if st.floor == 5 and st.bossHp > 0.0:
  sc.circle("bossGlow", [st.bossX, st.bossY], 1.4, stroke: "#EC4899", fill: "#EC489933")
  sc.circle("boss", [st.bossX, st.bossY], 0.92, stroke: "#FDE047", fill: "#4C1D95")
  sc.label("bossLbl", [st.bossX - 1.3, st.bossY + 1.35], "👑 BOSS {st.bossHp.toInt()}", color: "#F472B6")

sc.overlay(
  title: "🏰 زنزانة الكريستال · LV {st.lv} · طابق {st.floor}/5",
  subtitle: st.msg,
  bar: if st.floor == 5 and st.bossHp > 0.0: ["👑 زعيم الكريستال", st.bossHp, 220.0, "#EC4899"] else: ["❤️ الحياة HP", st.hp, st.maxHp, "#10B981"],
  banner: if st.won: "🏆 سيطرت على زنزانة الكريستال!" else if st.over: "💀 سقط البطل — اضغط 🔄 زنزانة جديدة" else: null,
  stats: [["MP", st.mp.toInt(), "#38BDF8"], ["الذهب", "{st.gold} 🪙", "#FDE047"], ["جرعات", "{st.potions} 🧪", "#34D399"]]
)
sc.render()
''');
  return ws;
}

// ============================================================================
// 3. CHRONICLES OF LEGENDS — Classic 5-Boss Turn-Based Tactical RPG
// ============================================================================

QudsWorkspace _buildChroniclesTurnRpg() {
  final ws = QudsWorkspace(name: 'Chronicles of Legends RPG');
  ws.writeFile('main.quds', r'''
# 📜 سجلات الأساطير RPG — Classic Turn-Based Tactical RPG
use quds:viz as viz
use quds:audio as audio
use dart:math as math

clk = viz.animate(fps: 60)

st = viz.store(
  hp: 140.0, maxHp: 140.0, mp: 100.0, maxMp: 100.0, fury: 0.0,
  lv: 1, xp: 0, xpNext: 60, atk: 24.0, gold: 40, potions: 3,
  chapter: 1, bossHp: 110.0, bossMaxHp: 110.0,
  guarding: false, heroAnim: 0.0, bossAnim: 0.0, fxKind: 0, fxT: 0.0,
  over: false, won: false,
  log: "⚔️ اختر حركتك التكتيكية ضد زعيم الفصل الأول!"
)

bossName(ch: int) -> String:
  if ch == 1:
    return "زعيم الغوبلن"
  if ch == 2:
    return "عملاق الرمال"
  if ch == 3:
    return "ساحر الصقيع"
  if ch == 4:
    return "التنين القرمزي"
  return "إمبراطور الظلام"

bossTurn() -> void:
  if st.bossHp <= 0.0:
    st.xp += 45 + st.chapter * 18
    st.gold += 60 + st.chapter * 25
    if st.xp >= st.xpNext:
      st.xp -= st.xpNext
      st.lv += 1
      st.xpNext = st.lv * 75
      st.maxHp += 30.0
      st.hp = st.maxHp
      st.maxMp += 20.0
      st.mp = st.maxMp
      st.atk += 9.0
      st.potions += 1
    if st.chapter >= 5:
      st.won = true
      st.log = "🏆 نصر أسطوري! هزمت جميع زعماء سجلات الأساطير!"
      audio.sfx("win")
      return
    st.chapter += 1
    st.bossMaxHp = 95.0 + st.chapter * 52.0
    st.bossHp = st.bossMaxHp
    st.guarding = false
    st.log = "🌟 فصل {st.chapter}/5: ظهر {bossName(st.chapter)}! (مستواك LV {st.lv})"
    audio.sfx("win")
    return

  var rawDmg = 14.0 + st.chapter * 6.5
  if st.guarding:
    rawDmg = rawDmg * 0.35
    st.guarding = false
  st.hp = math.max(0.0, st.hp - rawDmg)
  st.fury = math.min(100.0, st.fury + 24.0)
  st.bossAnim = 0.35
  if st.hp <= 0.0:
    st.over = true
    st.log = "💀 هزمك {bossName(st.chapter)}! اضغط 🔄 مغامرة جديدة"
    audio.sfx("gameover")

@viz.on("slash", caption: "⚔️ ضربة السيف")
onSlash():
  if not st.over and not st.won:
    dmg = st.atk + st.lv * 5.0
    st.bossHp = math.max(0.0, st.bossHp - dmg)
    st.fury = math.min(100.0, st.fury + 22.0)
    st.mp = math.min(st.maxMp, st.mp + 10.0)
    st.heroAnim = 0.38
    st.fxKind = 1
    st.fxT = 0.42
    st.log = "⚔️ ضربة السيف ألحقت -{dmg.toInt()} ضرر بـ {bossName(st.chapter)}!"
    audio.sfx("laser")
    bossTurn()

@viz.on("fire", caption: "🔥 لهب العنقاء (25 MP)")
onFire():
  if not st.over and not st.won and st.mp >= 25.0:
    st.mp -= 25.0
    dmg = (st.atk + st.lv * 7.0) * 1.85
    st.bossHp = math.max(0.0, st.bossHp - dmg)
    st.fury = math.min(100.0, st.fury + 18.0)
    st.heroAnim = 0.42
    st.fxKind = 2
    st.fxT = 0.5
    st.log = "🔥 لهب العنقاء! ضربة سحرية -{dmg.toInt()}!"
    audio.sfx("explosion")
    bossTurn()

@viz.on("guard", caption: "🛡️ درع النور (+35 MP)")
onGuard():
  if not st.over and not st.won:
    st.guarding = true
    st.mp = math.min(st.maxMp, st.mp + 35.0)
    st.hp = math.min(st.maxHp, st.hp + 14.0)
    st.fxKind = 3
    st.fxT = 0.48
    st.log = "🛡️ درع النور مفعل! تقليل الضرر 65% + استعادة 35 MP"
    audio.sfx("powerup")
    bossTurn()

@viz.on("limit", caption: "⚡ القاضية (100% غضب)")
onLimit():
  if not st.over and not st.won and st.fury >= 100.0:
    st.fury = 0.0
    dmg = (st.atk + st.lv * 10.0) * 3.1
    st.bossHp = math.max(0.0, st.bossHp - dmg)
    st.heroAnim = 0.55
    st.fxKind = 4
    st.fxT = 0.65
    st.log = "⚡ الضربة القاضية الأسطورية! -{dmg.toInt()} ضرر هائل!"
    audio.sfx("win")
    bossTurn()

@viz.on("heal", caption: "🧪 جرعة شفاء")
onHeal():
  if not st.over and not st.won and st.potions > 0:
    st.potions -= 1
    st.hp = math.min(st.maxHp, st.hp + 70.0)
    st.log = "🧪 جرعة الشفاء! +70 HP (متبقي {st.potions})"
    audio.sfx("powerup")
    bossTurn()

@viz.on("upgrade", caption: "⚒️ تطوير السيف (50 🪙)")
onUpgrade():
  if not st.over and not st.won and st.gold >= 50:
    st.gold -= 50
    st.atk += 10.0
    st.potions += 1
    st.log = "⚒️ تم صقل سيفك! هجوم +{10} الآن ({st.atk.toInt()}) + جرعة!"
    audio.sfx("coin")

@viz.on("reset", caption: "🔄 مغامرة جديدة")
onReset():
  st.reset()
  audio.sfx("powerup")

if st.heroAnim > 0.0:
  st.heroAnim = math.max(0.0, st.heroAnim - clk.dt)
if st.bossAnim > 0.0:
  st.bossAnim = math.max(0.0, st.bossAnim - clk.dt)
if st.fxT > 0.0:
  st.fxT = math.max(0.0, st.fxT - clk.dt)

sc = viz.scene("📜 سجلات الأساطير RPG", xMin: -6.0, xMax: 6.0, yMin: -5.5, yMax: 5.5, background: "#090616")
sc.polygon("sky", [[-6.0, -1.2], [6.0, -1.2], [6.0, 5.5], [-6.0, 5.5]], stroke: "#00000000", fill: "#140B2D", closed: true)
sc.polygon("ground", [[-6.0, -5.5], [6.0, -5.5], [6.0, -1.2], [-6.0, -1.2]], stroke: "#6366F1", fill: "#1E1438", closed: true)
sc.circle("moon", [0.0, 3.3], 1.15, stroke: "#FDE04755", fill: "#FDE04722")

# Hero Paladin on left
hx = -3.0 + (if st.heroAnim > 0.0: math.sin(st.heroAnim * 8.0) * 1.6 else: 0.0)
hy = -0.4 + math.sin(clk.time * 3.0) * 0.12
sc.circle("heroAura", [hx, hy], 1.25, stroke: if st.guarding: "#38BDF8" else: "#F59E0B55", fill: "#2563EB22")
sc.circle("heroBody", [hx, hy], 0.82, stroke: "#FDE047", fill: "#1D4ED8")
sc.label("heroEmoji", [hx - 0.55, hy], "🛡️⚔️", color: "#FFFFFF")
sc.label("heroStat", [-4.6, -2.15], "البطل LV {st.lv} · HP {st.hp.toInt()}/{st.maxHp.toInt()}", color: "#38BDF8")

# Boss on right
bx = 3.0 - (if st.bossAnim > 0.0: math.sin(st.bossAnim * 9.0) * 1.6 else: 0.0)
by = -0.2 + math.cos(clk.time * 2.6) * 0.16
sc.circle("bossAura", [bx, by], 1.65, stroke: "#EC489988", fill: "#EC489922")
sc.circle("bossBody", [bx, by], 1.15, stroke: "#F43F5E", fill: "#581C87")
sc.label("bossEmoji", [bx - 0.45, by], if st.chapter == 5: "👑🐉" else: "👹", color: "#FFFFFF")
sc.label("bossStat", [1.1, -2.15], "{bossName(st.chapter)} · HP {st.bossHp.toInt()}", color: "#F472B6")

# Spell VFX
if st.fxT > 0.0:
  if st.fxKind == 1:
    sc.segment("slash1", [bx - 1.1, by - 1.1], [bx + 1.1, by + 1.1], color: "#FDE047")
    sc.segment("slash2", [bx - 1.1, by + 1.1], [bx + 1.1, by - 1.1], color: "#38BDF8")
  else if st.fxKind == 2:
    sc.circle("fireFx", [bx, by], 1.85, stroke: "#F97316", fill: "#F9731655")
  else if st.fxKind == 3:
    sc.circle("guardFx", [hx, hy], 1.55, stroke: "#38BDF8", fill: "#38BDF844")
  else if st.fxKind == 4:
    sc.circle("limitFx", [bx, by], 2.5, stroke: "#FDE047", fill: "#EC489955")

sc.overlay(
  title: "📜 سجلات الأساطير · فصل {st.chapter}/5 · LV {st.lv}",
  subtitle: st.log,
  bar: ["👑 {bossName(st.chapter)}", st.bossHp, st.bossMaxHp, "#EC4899"],
  banner: if st.won: "🏆 نصر أسطوري! أتممت جميع الفصول!" else if st.over: "💀 سقط البطل — اضغط 🔄 مغامرة جديدة" else: null,
  stats: [["⚡ الغضب", "{st.fury.toInt()}%", "#FDE047"], ["MP", st.mp.toInt(), "#38BDF8"], ["الذهب", "{st.gold} 🪙", "#F59E0B"]]
)
sc.render()
''');
  return ws;
}

// ============================================================================
// 4. SKY GUARDIAN RPG — Aerial Fantasy RPG with Level-Up Arcane Bolts
// ============================================================================

QudsWorkspace _buildSkyGuardianRpg() {
  final ws = QudsWorkspace(name: 'Sky Guardian RPG');
  ws.writeFile('main.quds', r'''
# 🪽 حارس السماء RPG: قلعة السحاب — Aerial Fantasy Action RPG
use quds:viz as viz
use quds:audio as audio
use dart:math as math

clk = viz.animate(fps: 60)
ptr = viz.pointer()

st = viz.store(
  px: 0.0, hp: 100.0, maxHp: 100.0, mp: 100.0,
  lv: 1, xp: 0, xpNext: 60, gold: 0, kills: 0,
  stormT: 0.0, wardT: 0.0, shotCd: 0.0, over: false, won: false,
  ex: [-3.2, 0.0, 3.2, -1.6], ey: [4.8, 6.4, 5.2, 7.6], ehp: [25.0, 25.0, 30.0, 30.0],
  bx: [], by: [],
  bossHp: 240.0, bossX: 0.0,
  msg: "حرّك حارس السماء بإصبعك · ارفع مستواك لتطوير طلقات المانا الخماسية!"
)

@viz.on("storm", caption: "🌠 عاصفة النجوم (35 MP)")
onStorm():
  if not st.over and not st.won and st.mp >= 35.0:
    st.mp -= 35.0
    st.stormT = 0.7
    audio.sfx("explosion")
    for i in 0..3:
      st.ehp[i] = math.max(0.0, st.ehp[i] - (45.0 + st.lv * 12.0))
      if st.ehp[i] <= 0.0:
        st.kills += 1
        st.xp += 22
        st.gold += 20
        st.ey[i] = 6.8 + i * 0.9
        st.ehp[i] = 25.0 + st.lv * 10.0
    if st.lv >= 5 and st.bossHp > 0.0:
      st.bossHp = math.max(0.0, st.bossHp - 55.0)
      if st.bossHp <= 0.0:
        st.won = true
        st.msg = "🏆 سقط عملاق السماء! حارس السماء الأسطوري!"
        audio.sfx("win")
    st.msg = "🌠 عاصفة النجوم سحقت الأعداء في السماء!"

@viz.on("ward", caption: "🛡️ هالة الحماية (25 MP)")
onWard():
  if not st.over and not st.won and st.mp >= 25.0:
    st.mp -= 25.0
    st.wardT = 4.0
    st.hp = math.min(st.maxHp, st.hp + 20.0)
    st.msg = "🛡️ هالة الحماية السماوية مفعّلة +20 HP!"
    audio.sfx("powerup")

@viz.on("reset", caption: "🔄 رحلة جديدة")
onReset():
  st.reset()
  audio.sfx("powerup")

if not st.over and not st.won:
  if st.stormT > 0.0:
    st.stormT = math.max(0.0, st.stormT - clk.dt)
  if st.wardT > 0.0:
    st.wardT = math.max(0.0, st.wardT - clk.dt)
  st.mp = math.min(100.0, st.mp + clk.dt * 8.0)

  if ptr.down:
    tx = math.max(-4.3, math.min(4.3, ptr.x * 5.2))
    st.px = st.px + (tx - st.px) * math.min(1.0, clk.dt * 12.0)

  # Auto arcane bolts scaled by RPG Level!
  st.shotCd -= clk.dt
  if st.shotCd <= 0.0:
    st.shotCd = math.max(0.14, 0.30 - st.lv * 0.03)
    st.bx.add(st.px)
    st.by.add(-3.4)
    if st.lv >= 2:
      st.bx.add(st.px - 0.55)
      st.by.add(-3.6)
      st.bx.add(st.px + 0.55)
      st.by.add(-3.6)
    if st.lv >= 4:
      st.bx.add(st.px - 1.1)
      st.by.add(-3.8)
      st.bx.add(st.px + 1.1)
      st.by.add(-3.8)

  # Move bolts & check hits
  var nbx = []
  var nby = []
  var bi = 0
  while bi < st.bx.length:
    x = st.bx[bi]
    y = st.by[bi] + 13.0 * clk.dt
    var alive = y < 6.2
    if alive:
      for i in 0..3:
        if alive and (x - st.ex[i]).abs() < 0.72 and (y - st.ey[i]).abs() < 0.72:
          st.ehp[i] -= (12.0 + st.lv * 4.0)
          alive = false
          if st.ehp[i] <= 0.0:
            st.kills += 1
            st.xp += 20
            st.gold += 18
            st.ey[i] = 6.6 + (i % 3) * 1.1
            st.ex[i] = (((clk.frame + i * 9) % 7) - 3) * 1.25
            st.ehp[i] = 24.0 + st.lv * 9.0
            audio.sfx("coin")
      if alive and st.lv >= 5 and st.bossHp > 0.0 and (x - st.bossX).abs() < 1.5 and (y - 3.6).abs() < 1.2:
        st.bossHp = math.max(0.0, st.bossHp - (11.0 + st.lv * 3.0))
        alive = false
        if st.bossHp <= 0.0:
          st.won = true
          st.msg = "🏆 انتصر حارس السماء على عملاق السحاب!"
          audio.sfx("win")
    if alive:
      nbx.add(x)
      nby.add(y)
    bi += 1
  st.bx = nbx
  st.by = nby

  # Level up
  if st.xp >= st.xpNext and st.lv < 5:
    st.xp -= st.xpNext
    st.lv += 1
    st.xpNext = st.lv * 70
    st.maxHp += 20.0
    st.hp = st.maxHp
    st.msg = "⭐ ترقية المستوى! LV {st.lv} — طلقات مانا مطوّرة!"
    audio.sfx("win")

  # Enemies descend
  for i in 0..3:
    st.ey[i] -= (1.8 + st.lv * 0.25) * clk.dt
    if st.ey[i] < -5.8:
      st.ey[i] = 6.5 + i * 0.8
      st.ex[i] = (((clk.frame + i * 5) % 7) - 3) * 1.25
    if (st.ex[i] - st.px).abs() < 0.85 and (st.ey[i] + 4.0).abs() < 0.85:
      if st.wardT <= 0.0:
        st.hp = math.max(0.0, st.hp - 18.0)
        audio.sfx("explosion")
        if st.hp <= 0.0:
          st.over = true
          st.msg = "💀 سقط الحارس! اضغط 🔄 رحلة جديدة"
          audio.sfx("gameover")
      st.ey[i] = 6.8

  if st.lv >= 5 and st.bossHp > 0.0:
    st.bossX = math.sin(clk.time * 1.6) * 3.2

sc = viz.scene("🪽 حارس السماء RPG", xMin: -5.2, xMax: 5.2, yMin: -6.2, yMax: 6.2, background: "#061529")
sc.circle("sun", [2.6, 3.8], 1.5, stroke: "#38BDF844", fill: "#0EA5E922")
for c in 0..4:
  cy = ((c * 2.7 - clk.time * 1.4) % 12.0) - 6.0
  sc.circle("cloud_{c}", [((c * 3) % 7) - 3.0, cy], 0.9, stroke: "#00000000", fill: "#38BDF818")

if st.stormT > 0.0:
  sc.circle("stormFx", [0.0, 0.5], 4.8, stroke: "#38BDF8", fill: "#38BDF833")

# Hero Sky Mage
if st.wardT > 0.0:
  sc.circle("wardFx", [st.px, -4.0], 1.15, stroke: "#34D399", fill: "#34D39922")
sc.polygon("heroWing", [[st.px, -3.2], [st.px - 0.85, -4.4], [st.px, -4.1], [st.px + 0.85, -4.4]], stroke: "#FDE047", fill: "#06B6D4", closed: true)

var k = 0
while k < st.bx.length:
  sc.circle("bolt_{k}", [st.bx[k], st.by[k]], 0.16, stroke: "#FDE047", fill: "#38BDF8")
  k += 1

for i in 0..3:
  sc.circle("wyvern_{i}", [st.ex[i], st.ey[i]], 0.52, stroke: "#EC4899", fill: "#7C3AED")
  sc.label("wLbl_{i}", [st.ex[i] - 0.25, st.ey[i]], "🦇", color: "#FFFFFF")

if st.lv >= 5 and st.bossHp > 0.0:
  sc.circle("skyBoss", [st.bossX, 3.6], 1.15, stroke: "#FDE047", fill: "#BE185D")
  sc.label("bossTxt", [st.bossX - 1.4, 5.05], "👑 عملاق السماء {st.bossHp.toInt()}", color: "#FDE047")

sc.overlay(
  title: "🪽 حارس السماء RPG · LV {st.lv}/5",
  subtitle: st.msg,
  bar: if st.lv >= 5 and st.bossHp > 0.0: ["👑 عملاق السماء", st.bossHp, 240.0, "#EC4899"] else: ["❤️ الحياة HP", st.hp, st.maxHp, "#06B6D4"],
  banner: if st.won: "🏆 حارس السماء الأسطوري!" else if st.over: "💀 انتهت الرحلة — اضغط 🔄 رحلة جديدة" else: null,
  stats: [["MP", st.mp.toInt(), "#38BDF8"], ["XP", "{st.xp}/{st.xpNext}", "#F59E0B"], ["الذهب", "{st.gold} 🪙", "#FDE047"]]
)
sc.render()
''');
  return ws;
}

// ============================================================================
// 5. CYBER NEON QUEST RPG — Cyberpunk Action RPG with Katana, Hack & Overclock
// ============================================================================

QudsWorkspace _buildCyberNeonQuestRpg() {
  final ws = QudsWorkspace(name: 'Cyber Neon Quest RPG');
  ws.writeFile('main.quds', r'''
# 🤖 أسطورة النيون السيبراني RPG — Cyberpunk Action RPG
use quds:viz as viz
use quds:audio as audio
use dart:math as math

clk = viz.animate(fps: 60)
ptr = viz.pointer()

st = viz.store(
  px: 0.0, py: -2.8,
  hp: 110.0, maxHp: 110.0, en: 100.0,
  lv: 1, xp: 0, xpNext: 55, atk: 22.0, credits: 50,
  district: 1, kills: 0, katanaT: 0.0, hackT: 0.0, over: false, won: false,
  ex: [-3.0, 3.0, 0.0], ey: [3.2, 3.2, 4.5], ehp: [42.0, 42.0, 52.0],
  bossHp: 250.0, bossX: 0.0, bossY: 3.4,
  msg: "ساحة النيون السيبراني · ⚡ كاتانا · 🧬 اختراق EMP · ⚒️ تطوير السلاح"
)

@viz.on("katana", caption: "⚡ كاتانا البلازما")
onKatana():
  if not st.over and not st.won:
    st.katanaT = 0.32
    audio.sfx("laser")
    dmg = st.atk + st.lv * 7.0
    for i in 0..2:
      d = math.sqrt((st.ex[i] - st.px) * (st.ex[i] - st.px) + (st.ey[i] - st.py) * (st.ey[i] - st.py))
      if d < 3.6:
        st.ehp[i] = math.max(0.0, st.ehp[i] - dmg)
        if st.ehp[i] <= 0.0:
          st.kills += 1
          st.xp += 25
          st.credits += 35
          st.ex[i] = (((clk.frame + i * 7) % 7) - 3) * 1.3
          st.ey[i] = 4.2
          st.ehp[i] = 40.0 + st.district * 14.0
          audio.sfx("coin")
    if st.district == 5 and st.bossHp > 0.0:
      bd = math.sqrt((st.bossX - st.px) * (st.bossX - st.px) + (st.bossY - st.py) * (st.bossY - st.py))
      if bd < 4.5:
        st.bossHp = math.max(0.0, st.bossHp - dmg * 1.2)
        if st.bossHp <= 0.0:
          st.won = true
          st.msg = "🏆 تم تحرير مدينة النيون من الآلي الأعظم!"
          audio.sfx("win")

@viz.on("hack", caption: "🧬 اختراق EMP (30 EN)")
onHack():
  if not st.over and not st.won and st.en >= 30.0:
    st.en -= 30.0
    st.hackT = 0.65
    audio.sfx("explosion")
    dmg = (st.atk + st.lv * 8.0) * 1.75
    for i in 0..2:
      st.ehp[i] = math.max(0.0, st.ehp[i] - dmg)
      if st.ehp[i] <= 0.0:
        st.kills += 1
        st.xp += 28
        st.credits += 40
        st.ex[i] = (((clk.frame + i * 5) % 7) - 3) * 1.3
        st.ey[i] = 4.3
        st.ehp[i] = 40.0 + st.district * 14.0
    if st.district == 5 and st.bossHp > 0.0:
      st.bossHp = math.max(0.0, st.bossHp - dmg)
      if st.bossHp <= 0.0:
        st.won = true
        st.msg = "🏆 الاختراق السيبراني دمّر الآلي الأعظم!"
        audio.sfx("win")
    st.msg = "🧬 موجة EMP سيبرانية! ضرر -{dmg.toInt()}"

@viz.on("repair", caption: "💚 إصلاح نانو (25 EN)")
onRepair():
  if not st.over and not st.won and st.en >= 25.0:
    st.en -= 25.0
    st.hp = math.min(st.maxHp, st.hp + 45.0)
    st.msg = "💚 إصلاح نانو ناجح! +45 HP"
    audio.sfx("powerup")

@viz.on("upgrade", caption: "⚒️ Overclock (50 Cr)")
onUpgrade():
  if not st.over and not st.won and st.credits >= 50:
    st.credits -= 50
    st.atk += 10.0
    st.maxHp += 15.0
    st.hp = math.min(st.maxHp, st.hp + 20.0)
    st.msg = "⚒️ Overclock! سلاح الكاتانا الآن بقوة {st.atk.toInt()}!"
    audio.sfx("coin")

@viz.on("reset", caption: "🔄 مهمة جديدة")
onReset():
  st.reset()
  audio.sfx("powerup")

if not st.over and not st.won:
  if st.katanaT > 0.0:
    st.katanaT = math.max(0.0, st.katanaT - clk.dt)
  if st.hackT > 0.0:
    st.hackT = math.max(0.0, st.hackT - clk.dt)
  st.en = math.min(100.0, st.en + clk.dt * 9.0)

  if ptr.down:
    tx = math.max(-4.4, math.min(4.4, ptr.x * 5.0))
    ty = math.max(-5.0, math.min(5.0, ptr.y * 5.8))
    dx = tx - st.px
    dy = ty - st.py
    d = math.sqrt(dx * dx + dy * dy)
    if d > 0.15:
      st.px = math.max(-4.5, math.min(4.5, st.px + (dx / d) * 6.8 * clk.dt))
      st.py = math.max(-5.1, math.min(5.1, st.py + (dy / d) * 6.8 * clk.dt))

  if st.xp >= st.xpNext and st.lv < 5:
    st.xp -= st.xpNext
    st.lv += 1
    st.xpNext = st.lv * 65
    st.maxHp += 20.0
    st.hp = st.maxHp
    st.atk += 8.0
    st.msg = "⭐ ترقية السايبر-ساموراي! LV {st.lv}"
    audio.sfx("win")

  st.district = math.min(5, (st.kills / 3.0).floor().toInt() + 1)

  for i in 0..2:
    dx = st.px - st.ex[i]
    dy = st.py - st.ey[i]
    d = math.sqrt(dx * dx + dy * dy)
    if d > 0.85:
      spd = 1.8 + st.district * 0.25 + i * 0.2
      st.ex[i] = st.ex[i] + (dx / d) * spd * clk.dt
      st.ey[i] = st.ey[i] + (dy / d) * spd * clk.dt
    else:
      st.hp = math.max(0.0, st.hp - (13.0 + st.district * 2.5) * clk.dt)
      if st.hp <= 0.0:
        st.over = true
        st.msg = "💀 انقطع الاتصال السيبراني! اضغط 🔄 مهمة جديدة"
        audio.sfx("gameover")

  if st.district == 5 and st.bossHp > 0.0:
    st.bossX = math.sin(clk.time * 1.7) * 3.0

sc = viz.scene("🤖 أسطورة النيون السيبراني RPG", xMin: -5.4, xMax: 5.4, yMin: -6.4, yMax: 6.4, background: "#030712")
sc.polygon("gridBox", [[-4.9, -5.5], [4.9, -5.5], [4.9, 5.5], [-4.9, 5.5]], stroke: "#10B981", fill: "#07101F", closed: true)
for g in -4..4:
  sc.segment("cgx_{g}", [g * 1.1, -5.4], [g * 1.1, 5.4], color: "#06B6D422")
  sc.segment("cgy_{g}", [-4.8, g * 1.2], [4.8, g * 1.2], color: "#EC489922")

if st.hackT > 0.0:
  sc.circle("empWave", [st.px, st.py], 1.2 + (0.65 - st.hackT) * 7.5, stroke: "#10B981", fill: "#10B98133")
if st.katanaT > 0.0:
  sc.circle("katanaArc", [st.px, st.py], 1.9, stroke: "#06B6D4", fill: "#06B6D433")

sc.circle("cyberHero", [st.px, st.py], 0.52, stroke: "#10B981", fill: "#0EA5E9")
sc.label("heroIcon", [st.px - 0.25, st.py], "🤖", color: "#FFFFFF")

for i in 0..2:
  sc.circle("drone_{i}", [st.ex[i], st.ey[i]], 0.48, stroke: "#EC4899", fill: "#831843")
  sc.label("dIcon_{i}", [st.ex[i] - 0.25, st.ey[i]], "👾", color: "#FFFFFF")

if st.district == 5 and st.bossHp > 0.0:
  sc.circle("mechBoss", [st.bossX, st.bossY], 1.05, stroke: "#10B981", fill: "#701A75")
  sc.label("mLbl", [st.bossX - 1.5, st.bossY + 1.4], "🤖 الآلي الأعظم {st.bossHp.toInt()}", color: "#34D399")

sc.overlay(
  title: "🤖 النيون السيبراني RPG · LV {st.lv} · حي {st.district}/5",
  subtitle: st.msg,
  bar: if st.district == 5 and st.bossHp > 0.0: ["🤖 الآلي الأعظم", st.bossHp, 250.0, "#EC4899"] else: ["❤️ الصحة HP", st.hp, st.maxHp, "#10B981"],
  banner: if st.won: "🏆 تحرّرت مدينة النيون!" else if st.over: "💀 انقطع الاتصال — اضغط 🔄 مهمة جديدة" else: null,
  stats: [["⚡ EN", st.en.toInt(), "#06B6D4"], ["⚔️ ATK", st.atk.toInt(), "#FDE047"], ["💳 Cr", st.credits, "#34D399"]]
)
sc.render()
''');
  return ws;
}

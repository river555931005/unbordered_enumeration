import fs from "node:fs/promises";
import path from "node:path";
import { Presentation, PresentationFile } from "@oai/artifact-tool";

const OUT = "D:/SII/unbordered_enumeration/unbordered_methods_and_benchmark.pptx";
const PREVIEW_DIR = "D:/SII/unbordered_enumeration/deck_build/rendered";

const W = 1280;
const H = 720;
const C = {
  bg: "#F7F7F4",
  paper: "#FFFFFF",
  ink: "#17212B",
  muted: "#5F6973",
  faint: "#E5E7E6",
  line: "#AEB5B8",
  accent: "#287D78",
  accentSoft: "#DDEDEA",
  darkSoft: "#E9ECEC",
  warn: "#8C6332",
  warnSoft: "#F0E8DD",
};

const presentation = Presentation.create({ slideSize: { width: W, height: H } });

function addText(slide, text, x, y, w, h, opts = {}) {
  const shape = slide.shapes.add({
    geometry: "textbox",
    name: opts.name,
    position: { left: x, top: y, width: w, height: h },
    fill: opts.fill ?? "none",
    line: opts.line ?? { style: "solid", fill: "none", width: 0 },
    borderRadius: opts.radius,
  });
  shape.text = text;
  shape.text.style = {
    fontSize: opts.size ?? 22,
    bold: opts.bold ?? false,
    color: opts.color ?? C.ink,
    alignment: opts.align ?? "left",
  };
  return shape;
}

function addBox(slide, text, x, y, w, h, opts = {}) {
  const geometry = opts.geometry ?? "roundRect";
  const config = {
    geometry,
    name: opts.name,
    position: { left: x, top: y, width: w, height: h },
    fill: opts.fill ?? C.paper,
    line: { style: opts.dashed ? "dashed" : "solid", fill: opts.stroke ?? C.line, width: opts.lineWidth ?? 1.5 },
  };
  if (["rect", "textbox", "roundRect"].includes(geometry)) {
    config.borderRadius = opts.radius ?? "rounded-xl";
  }
  const shape = slide.shapes.add(config);
  shape.text = text;
  shape.text.style = {
    fontSize: opts.size ?? 20,
    bold: opts.bold ?? false,
    color: opts.color ?? C.ink,
    alignment: opts.align ?? "center",
  };
  return shape;
}

function addArrow(slide, x, y, w, h, opts = {}) {
  return slide.shapes.add({
    geometry: opts.down ? "downArrow" : "rightArrow",
    position: { left: x, top: y, width: w, height: h },
    fill: opts.fill ?? C.line,
    line: { style: "solid", fill: "none", width: 0 },
  });
}

function addLine(slide, x, y, w, h, opts = {}) {
  const left = w < 0 ? x + w : x;
  const top = h < 0 ? y + h : y;
  return slide.shapes.add({
    geometry: "line",
    position: { left, top, width: Math.abs(w), height: Math.abs(h) },
    fill: "none",
    line: { style: opts.dashed ? "dashed" : "solid", fill: opts.fill ?? C.line, width: opts.width ?? 2 },
  });
}

function addCircle(slide, text, x, y, d, opts = {}) {
  return addBox(slide, text, x, y, d, d, {
    geometry: "ellipse",
    fill: opts.fill ?? C.accentSoft,
    stroke: opts.stroke ?? C.accent,
    size: opts.size ?? 22,
    bold: opts.bold ?? true,
    color: opts.color ?? C.ink,
  });
}

function addHeader(slide, title, kicker, page) {
  slide.background.fill = C.bg;
  addText(slide, kicker.toUpperCase(), 72, 38, 300, 24, { size: 13, bold: true, color: C.accent });
  addText(slide, title, 72, 72, 1120, 55, { size: 38, bold: true });
  addLine(slide, 72, 137, 1136, 0, { fill: C.faint, width: 1 });
  addText(slide, String(page).padStart(2, "0"), 1165, 650, 42, 22, { size: 13, color: C.muted, align: "right" });
}

function addNote(slide, sources, presenter = "") {
  const lines = [presenter, "", "[Sources]", ...sources.map((s) => `- ${s}`)].filter((x, i) => x || i > 0);
  slide.speakerNotes.textFrame.setText(lines.join("\n"));
  slide.speakerNotes.setVisible(false);
}

function wordCells(slide, chars, x, y, cell = 44, active = []) {
  chars.forEach((ch, i) => {
    addBox(slide, ch, x + i * cell, y, cell - 4, cell - 4, {
      geometry: "rect",
      fill: active.includes(i) ? C.accentSoft : C.paper,
      stroke: active.includes(i) ? C.accent : C.line,
      size: 20,
      bold: active.includes(i),
      radius: 4,
    });
  });
}

// 1 — title
{
  const s = presentation.slides.add();
  s.background.fill = C.bg;
  addText(s, "UNBORDERED WORDS", 76, 56, 360, 24, { size: 14, bold: true, color: C.accent });
  addText(s, "幾種實作方法與\nBenchmark 原理", 76, 126, 590, 170, { size: 54, bold: true });
  addText(s, "從逐一判斷，到一次建立所有 rotation 的 indicator", 78, 320, 570, 60, { size: 23, color: C.muted });

  // hero diagram, arrows first
  addArrow(s, 734, 234, 80, 34, { fill: C.line });
  addArrow(s, 971, 234, 80, 34, { fill: C.line });
  addBox(s, "Lyndon\nword", 650, 180, 150, 140, { fill: C.paper, stroke: C.ink, size: 24, bold: true });
  addBox(s, "全域 repetition\n結構", 830, 180, 170, 140, { fill: C.accentSoft, stroke: C.accent, size: 22, bold: true });
  addBox(s, "rotation\nindicator", 1068, 180, 140, 140, { fill: C.paper, stroke: C.ink, size: 22, bold: true });
  const bits = [1, 0, 1, 1, 0, 1, 0, 1];
  bits.forEach((b, i) => addBox(s, String(b), 686 + i * 61, 445, 49, 49, {
    geometry: "rect", fill: b ? C.accentSoft : C.darkSoft, stroke: b ? C.accent : C.line,
    size: 20, bold: true, radius: 5,
  }));
  addText(s, "1 = unbordered　0 = bordered", 690, 515, 470, 28, { size: 18, color: C.muted, align: "center" });
  addText(s, "技術說明｜可編輯原生圖形｜數據圖表預留", 78, 636, 700, 24, { size: 14, color: C.muted });
  addNote(s, [
    "D:/SII/unbordered_enumeration/README.md",
    "D:/SII/unbordered_enumeration/src/enumeration.cc",
  ]);
}

// 2 — shared problem
{
  const s = presentation.slides.add();
  addHeader(s, "真正的工作：對同一個 word 的所有 rotation 做判定", "共同問題", 2);
  addText(s, "輸入只保存一個 Lyndon representative；輸出是一條長度 n 的布林 indicator。", 72, 153, 930, 35, { size: 20, color: C.muted });

  addText(s, "w = a b a c", 85, 222, 270, 34, { size: 25, bold: true });
  const rots = ["abac", "baca", "acab", "caba"];
  rots.forEach((r, i) => {
    wordCells(s, r.split(""), 94, 278 + i * 66, 48, [0]);
    addText(s, `rotation ${i}`, 305, 286 + i * 66, 130, 28, { size: 17, color: C.muted });
  });

  addArrow(s, 475, 338, 95, 40, { fill: C.line });
  addBox(s, "bordered?", 590, 274, 185, 168, { fill: C.accentSoft, stroke: C.accent, size: 28, bold: true });
  addArrow(s, 795, 338, 95, 40, { fill: C.line });

  addText(s, "indicator", 920, 232, 220, 34, { size: 25, bold: true, align: "center" });
  [1, 0, 1, 1].forEach((b, i) => addBox(s, String(b), 920 + i * 66, 293, 54, 54, {
    geometry: "rect", fill: b ? C.accentSoft : C.darkSoft, stroke: b ? C.accent : C.line,
    size: 24, bold: true, radius: 5,
  }));
  addBox(s, "逐一 predicate\nKMP / Nielsen recognizer\n約做 n 次長度 n 的判定", 897, 393, 290, 130, { fill: C.paper, stroke: C.line, size: 19 });
  addText(s, "或", 1014, 535, 60, 28, { size: 17, bold: true, color: C.muted, align: "center" });
  addBox(s, "全域 backend\n一次找出所有有 border 的 cuts", 897, 568, 290, 72, { fill: C.accentSoft, stroke: C.accent, size: 19, bold: true });
  addNote(s, [
    "D:/SII/unbordered_enumeration/src/enumeration.cc",
    "D:/SII/unbordered_enumeration/src/run_structure/repetition.cpp",
  ]);
}

// 3 — reduction geometry
{
  const s = presentation.slides.add();
  addHeader(s, "循環問題被攤平成 w + w + $ 上的區間覆蓋", "共同幾何", 3);
  addText(s, "每個 rotation 對應 doubled text 中的一個切點；跨過切點的週期重複，代表該 rotation 有 border。", 72, 153, 1090, 35, { size: 20, color: C.muted });

  const chars = "abacabac$".split("");
  wordCells(s, chars, 126, 238, 70, []);
  addText(s, "w", 250, 205, 180, 26, { size: 18, bold: true, color: C.accent, align: "center" });
  addText(s, "w", 528, 205, 180, 26, { size: 18, bold: true, color: C.accent, align: "center" });
  addLine(s, 404, 221, 0, 100, { fill: C.ink, width: 3 });
  addText(s, "rotation cut", 344, 328, 124, 28, { size: 17, bold: true, align: "center" });

  addBox(s, "period p", 242, 404, 350, 54, { fill: C.warnSoft, stroke: C.warn, size: 20, bold: true });
  addText(s, "repetition interval [start, end]", 245, 468, 350, 30, { size: 18, color: C.warn, align: "center" });
  addArrow(s, 625, 414, 105, 34, { fill: C.line });
  addBox(s, "覆蓋一段 rotation cuts", 758, 385, 336, 90, { fill: C.accentSoft, stroke: C.accent, size: 25, bold: true });

  addText(s, "covered", 196, 565, 110, 25, { size: 16, color: C.muted, align: "center" });
  const states = [1, 1, 0, 1, 0, 0, 1, 0];
  states.forEach((b, i) => addBox(s, b ? "B" : "U", 310 + i * 73, 548, 57, 57, {
    geometry: "rect", fill: b ? C.darkSoft : C.accentSoft, stroke: b ? C.line : C.accent,
    size: 20, bold: true, radius: 4,
  }));
  addText(s, "未被任何 relevant repetition 覆蓋的 cut ⇒ unbordered", 310, 619, 640, 28, { size: 19, bold: true, color: C.accent, align: "center" });
  addNote(s, [
    "D:/SII/unbordered_enumeration/src/run_structure/repetition.cpp — RotationCoverage::add / finish",
    "D:/SII/unbordered_enumeration/src/enumeration.cc — word + word + '$'",
  ]);
}

// 4 — master LZ
{
  const s = presentation.slides.add();
  addHeader(s, "Master：先找完整 repetitions，再轉成 indicator", "LZ / suffix-array 路線", 4);
  addText(s, "這條路線把『找 repetitions』與『建 coverage』分成兩個完整階段。", 72, 153, 950, 35, { size: 20, color: C.muted });

  [300, 523, 746, 969].forEach((x) => addArrow(s, x, 284, 72, 32, { fill: C.line }));
  const nodes = [
    ["w + w + $", "建立 doubled text"],
    ["SA / LZ parsing", "切出 LZ factors"],
    ["crossing repetitions", "跨 factor boundary 搜尋"],
    ["vector<tuple>", "物化所有 (s,e,p)"],
    ["difference array", "累加 coverage → indicator"],
  ];
  nodes.forEach((n, i) => {
    const x = 83 + i * 223;
    addBox(s, n[0], x, 233, 198, 92, { fill: i === 3 ? C.warnSoft : C.paper, stroke: i === 3 ? C.warn : C.line, size: 20, bold: true });
    addText(s, n[1], x, 338, 198, 48, { size: 16, color: C.muted, align: "center" });
  });

  addLine(s, 82, 432, 1110, 0, { fill: C.faint, width: 1 });
  addText(s, "主要固定成本", 83, 459, 180, 30, { size: 22, bold: true });
  const costs = [
    ["by value", "doubled text 再複製"],
    ["run list", "所有 repetitions 都存下來"],
    ["fresh vectors", "每個 Lyndon word 重配 buffer"],
  ];
  costs.forEach((c, i) => {
    const x = 300 + i * 286;
    addCircle(s, String(i + 1), x, 463, 48, { fill: C.warnSoft, stroke: C.warn, size: 18 });
    addText(s, c[0], x + 62, 458, 190, 26, { size: 19, bold: true, color: C.warn });
    addText(s, c[1], x + 62, 489, 200, 50, { size: 16, color: C.muted });
  });
  addBox(s, "優點：概念直接、backend 與 coverage 解耦\n代價：短 word 時，配置與物化成本可能大於演算法工作", 82, 575, 1110, 67, { fill: C.darkSoft, stroke: C.line, size: 19, bold: true });
  addNote(s, [
    "git master: src/run_structure/repetition.cpp — find_all_repetition",
    "git master: src/enumeration.cc — implicit_enumeration_single_word",
  ]);
}

// 5 — Main-Lorentz
{
  const s = presentation.slides.add();
  addHeader(s, "Main–Lorentz：遞迴只處理跨越中點的新 repetitions", "全域 backend", 5);
  addText(s, "把字串切半；子區間內部的 repetitions 交給遞迴，本層只找 crossing repetitions。", 72, 153, 1050, 35, { size: 20, color: C.muted });

  // tree edges first
  addLine(s, 410, 293, -170, 98, { fill: C.line, width: 2 });
  addLine(s, 410, 293, 170, 98, { fill: C.line, width: 2 });
  addLine(s, 240, 445, -85, 77, { fill: C.line, width: 2 });
  addLine(s, 240, 445, 85, 77, { fill: C.line, width: 2 });
  addLine(s, 580, 445, -85, 77, { fill: C.line, width: 2 });
  addLine(s, 580, 445, 85, 77, { fill: C.line, width: 2 });
  addBox(s, "whole text", 320, 235, 180, 66, { fill: C.accentSoft, stroke: C.accent, size: 22, bold: true });
  addBox(s, "left", 160, 390, 160, 58, { fill: C.paper, size: 20, bold: true });
  addBox(s, "right", 500, 390, 160, 58, { fill: C.paper, size: 20, bold: true });
  [100, 265, 440, 605].forEach((x, i) => addBox(s, i === 3 ? "covered" : "subrange", x, 520, 135, 52, {
    fill: i === 3 ? C.darkSoft : C.paper, stroke: C.line, size: 17, bold: i === 3,
  }));
  addText(s, "crossing search", 330, 319, 160, 28, { size: 17, bold: true, color: C.accent, align: "center" });

  addBox(s, "Coverage pruning", 780, 222, 360, 76, { fill: C.accentSoft, stroke: C.accent, size: 27, bold: true });
  addArrow(s, 923, 316, 54, 70, { fill: C.line, down: true });
  addBox(s, "如果某個 text range 對應的 cuts\n已全部 covered，就不再深入遞迴", 765, 405, 390, 105, { fill: C.paper, stroke: C.line, size: 21, bold: true });
  addBox(s, "適合：短字串、近週期輸入\n少數 crossing repetitions 可能很快覆蓋全部 rotations", 765, 555, 390, 78, { fill: C.darkSoft, stroke: C.line, size: 18 });
  addNote(s, [
    "D:/SII/unbordered_enumeration/src/run_structure/repetition.cpp — collect_main_lorentz_coverage",
    "D:/SII/unbordered_enumeration/src/run_structure/repetition.cpp — RotationCoverage::text_range_is_covered",
  ]);
}

// 6 — NSS
{
  const s = presentation.slides.add();
  addHeader(s, "NSS runs：由 Lyndon roots 直接恢復 maximal repetitions", "全域 backend", 6);
  addText(s, "每個 run 都含有 Lyndon root；root 可以由 next-smaller-suffix 關係定位。", 72, 153, 1030, 35, { size: 20, color: C.muted });

  // arrows before nodes
  addArrow(s, 335, 282, 75, 32, { fill: C.line });
  addArrow(s, 613, 282, 75, 32, { fill: C.line });
  addArrow(s, 891, 282, 75, 32, { fill: C.line });
  const ns = [
    ["suffixes", "從右向左掃描"],
    ["monotone stack", "求 nss[i]"],
    ["root S[i,nss[i])", "period = nss[i] − i"],
    ["extend L + R", "L + R ≥ period ⇒ run"],
  ];
  ns.forEach((n, i) => {
    const x = 83 + i * 278;
    addBox(s, n[0], x, 235, 245, 90, { fill: i === 2 ? C.accentSoft : C.paper, stroke: i === 2 ? C.accent : C.line, size: 21, bold: true });
    addText(s, n[1], x, 338, 245, 36, { size: 17, color: C.muted, align: "center" });
  });

  addText(s, "兩種 alphabet order", 84, 421, 275, 30, { size: 23, bold: true });
  addBox(s, "a < b < c", 84, 469, 210, 58, { fill: C.paper, stroke: C.accent, size: 21, bold: true });
  addBox(s, "c < b < a", 315, 469, 210, 58, { fill: C.paper, stroke: C.accent, size: 21, bold: true });
  addText(s, "一個 run 的 root 可能只在其中一種 order 下是 Lyndon。", 84, 545, 450, 58, { size: 18, color: C.muted });

  addBox(s, "為什麼快", 650, 420, 225, 55, { fill: C.accentSoft, stroke: C.accent, size: 23, bold: true });
  addText(s, "• 不建 suffix array\n• 不物化完整 run list\n• nss 比較時得到的 right LCE 直接重用", 650, 490, 480, 104, { size: 19 });
  addBox(s, "目前 caveat：common_prefix / common_suffix 仍是直接掃描；\n結構化輸入的最壞情況保證仍需進一步處理。", 650, 608, 500, 50, { fill: C.warnSoft, stroke: C.warn, size: 16, color: C.warn });
  addNote(s, [
    "D:/SII/unbordered_enumeration/src/run_structure/repetition.cpp — compute_nss / collect_nss_runs",
    "D:/SII/unbordered_enumeration/src/run_structure/repetition.h — RepetitionAlgorithm::NssRuns",
  ]);
}

// 7 — scratch
{
  const s = presentation.slides.add();
  addHeader(s, "RotationScratch：演算法不變，移除每個 word 的配置與複製", "實作層最佳化", 7);
  addText(s, "Enumeration 會呼叫 backend 數百萬次；可重用 context 讓配置成本只在第一次發生。", 72, 153, 1070, 35, { size: 20, color: C.muted });

  addText(s, "舊路徑", 85, 213, 200, 34, { size: 25, bold: true });
  [0, 1, 2].forEach((i) => {
    addBox(s, `word ${i + 1}`, 85, 271 + i * 106, 145, 60, { fill: C.paper, size: 19, bold: true });
    addArrow(s, 244, 287 + i * 106, 55, 28, { fill: C.line });
    addBox(s, "new string + vectors", 315, 267 + i * 106, 250, 68, { fill: C.warnSoft, stroke: C.warn, size: 18 });
  });

  addLine(s, 635, 205, 0, 425, { fill: C.faint, width: 2 });
  addText(s, "新路徑", 688, 213, 200, 34, { size: 25, bold: true });
  [0, 1, 2].forEach((i) => {
    addBox(s, `word ${i + 1}`, 688, 270 + i * 86, 135, 54, { fill: C.paper, size: 18, bold: true });
    addArrow(s, 839, 284 + i * 86, 55, 26, { fill: C.line });
  });
  addBox(s, "one reusable RotationScratch", 915, 257, 280, 246, { fill: C.accentSoft, stroke: C.accent, size: 24, bold: true });
  const fields = ["doubled", "lp / ls / pattern", "bordered", "next_uncovered", "uint64 indicator"];
  fields.forEach((f, i) => addBox(s, f, 944, 321 + i * 34, 220, 26, { geometry: "rect", fill: C.paper, stroke: C.line, size: 15, radius: 3 }));
  addText(s, "assign / resize 重用 capacity", 913, 523, 285, 30, { size: 17, bold: true, color: C.accent, align: "center" });
  addBox(s, "結果以 bitmap 查詢：scratch.is_unbordered(r)", 688, 586, 507, 58, { fill: C.darkSoft, stroke: C.line, size: 20, bold: true });
  addNote(s, [
    "D:/SII/unbordered_enumeration/src/run_structure/repetition.h — RotationScratch",
    "D:/SII/unbordered_enumeration/src/run_structure/repetition.cpp — find_unbordered_rotations / reset",
    "D:/SII/unbordered_enumeration/benchmarks/enum_throughput.cpp — run_alloc / run_reuse",
  ]);
}

// 8 — Nielsen
{
  const s = presentation.slides.add();
  addHeader(s, "Nielsen：從較短 unbordered parent 做中心插入", "生成式方法", 8);
  addText(s, "它不是逐 rotation 搜尋；它直接沿著生成樹建立下一個長度層級。", 72, 153, 1000, 35, { size: 20, color: C.muted });

  // tree arrows first
  addLine(s, 315, 298, -155, 110, { fill: C.line, width: 2 });
  addLine(s, 315, 298, 0, 110, { fill: C.line, width: 2 });
  addLine(s, 315, 298, 155, 110, { fill: C.line, width: 2 });
  addBox(s, "parent u", 225, 232, 180, 70, { fill: C.accentSoft, stroke: C.accent, size: 25, bold: true });
  ["uL a uR", "uL b uR", "uL c uR"].forEach((t, i) => addBox(s, t, 75 + i * 155, 410, 140, 58, { fill: C.paper, size: 18, bold: true }));
  addText(s, "odd target：插入 1 個中央字元，共 σ 個 children", 75, 487, 480, 35, { size: 19, bold: true, color: C.accent });

  addBox(s, "even target", 650, 220, 200, 58, { fill: C.darkSoft, stroke: C.line, size: 23, bold: true });
  addArrow(s, 720, 300, 58, 68, { down: true, fill: C.line });
  addBox(s, "插入中央 pair (x, y)", 620, 388, 260, 66, { fill: C.paper, size: 21, bold: true });
  addArrow(s, 895, 405, 70, 30, { fill: C.line });
  addBox(s, "Nielsen condition", 985, 382, 220, 78, { fill: C.accentSoft, stroke: C.accent, size: 22, bold: true });
  addText(s, "最多 σ² 個 candidates", 645, 476, 220, 28, { size: 18, color: C.muted, align: "center" });

  addBox(s, "原始 traversal 是 breadth-first", 650, 545, 555, 54, { fill: C.warnSoft, stroke: C.warn, size: 21, bold: true, color: C.warn });
  addText(s, "必須同時保留整個 level，記憶體隨輸出數量指數成長。", 651, 610, 552, 42, { size: 18, color: C.muted, align: "center" });
  addNote(s, [
    "D:/SII/unbordered_enumeration/src/enumeration.cc — nielsen_enumeration",
    "D:/SII/unbordered_enumeration/benchmarks/nielsen_kernel.cpp — expand_even / expand_odd",
  ]);
}

// 9 — sampling Nielsen
{
  const s = presentation.slides.add();
  addHeader(s, "Nielsen 能量到 n = 2k，因為只抽樣『一個 parent 的展開』", "Benchmark 核心", 9);
  addText(s, "這不是完整 enumerate 到 2048；它測量可獨立重複的 generating unit。", 72, 153, 1050, 35, { size: 20, color: C.muted });

  [292, 546, 800, 1054].forEach((x) => addArrow(s, x, 290, 60, 30, { fill: C.line }));
  const flow = [
    ["random word", "長度 n−2 / n−1"],
    ["KMP reject", "只接受 unbordered"],
    ["uniform parent", "計時區外 fixture"],
    ["Nielsen expansion", "真的做 center insertion"],
    ["materialize children", "每個 child 複製 n bytes"],
  ];
  flow.forEach((n, i) => {
    const x = 70 + i * 254;
    addBox(s, n[0], x, 242, 210, 88, { fill: i === 3 ? C.accentSoft : C.paper, stroke: i === 3 ? C.accent : C.line, size: 20, bold: true });
    addText(s, n[1], x, 342, 210, 44, { size: 16, color: C.muted, align: "center" });
  });

  addBox(s, "為什麼抽樣是均勻的？", 100, 444, 350, 55, { fill: C.darkSoft, stroke: C.line, size: 22, bold: true });
  addText(s, "均勻 random word\n條件化在 unbordered\n＝均勻 unbordered parent", 130, 520, 290, 100, { size: 21, bold: true, align: "center" });

  addBox(s, "估計量", 535, 444, 190, 55, { fill: C.accentSoft, stroke: C.accent, size: 23, bold: true });
  addText(s, "ns / output  =", 535, 528, 190, 34, { size: 22, bold: true, align: "center" });
  addText(s, "整批總時間 T", 748, 504, 235, 32, { size: 22, bold: true, align: "center" });
  addLine(s, 750, 548, 230, 0, { fill: C.ink, width: 2 });
  addText(s, "整批 children 數 C", 748, 559, 235, 32, { size: 22, bold: true, align: "center" });
  addText(s, "ratio of sums", 1002, 529, 180, 32, { size: 18, bold: true, color: C.accent, align: "center" });
  addBox(s, "空間由完整 level 的指數級\n降為 O(sample count × n)", 535, 613, 647, 47, { fill: C.paper, stroke: C.line, size: 18, bold: true });
  addNote(s, [
    "D:/SII/unbordered_enumeration/benchmarks/nielsen_kernel.cpp — sample_unbordered and main",
    "https://claude.ai/code/artifact/2ffa038c-4ad1-42d6-bba0-6542638fdf80",
  ], "強調：本頁說明的是 sampling estimator，不是完整 enumeration 到 n=2048。");
}

// 10 — two-side comparison
{
  const s = presentation.slides.add();
  addHeader(s, "公平比較：兩邊都抽樣自己的生成單位，再換成同一輸出單位", "Benchmark 設計", 10);
  addText(s, "比較的共同單位是『每產生一個 unbordered output word 的時間』。", 72, 153, 1000, 35, { size: 20, color: C.muted });

  addText(s, "Nielsen side", 115, 222, 330, 35, { size: 26, bold: true, color: C.accent, align: "center" });
  addArrow(s, 213, 338, 70, 30, { fill: C.line });
  addArrow(s, 392, 338, 70, 30, { fill: C.line });
  addBox(s, "uniform\nunbordered parent", 78, 294, 150, 116, { fill: C.paper, size: 20, bold: true });
  addBox(s, "center\ninsertion", 288, 294, 150, 116, { fill: C.accentSoft, stroke: C.accent, size: 21, bold: true });
  addBox(s, "children Cₙ", 498, 294, 145, 116, { fill: C.paper, size: 21, bold: true });
  addText(s, "Tₙ / Cₙ", 256, 440, 220, 42, { size: 29, bold: true, align: "center" });

  addLine(s, 667, 210, 0, 340, { fill: C.faint, width: 2 });
  addText(s, "Our backend side", 786, 222, 330, 35, { size: 26, bold: true, color: C.accent, align: "center" });
  addArrow(s, 860, 338, 70, 30, { fill: C.line });
  addArrow(s, 1039, 338, 70, 30, { fill: C.line });
  addBox(s, "uniform primitive\n→ least rotation", 722, 294, 160, 116, { fill: C.paper, size: 19, bold: true });
  addBox(s, "one backend\nindicator", 942, 294, 150, 116, { fill: C.accentSoft, stroke: C.accent, size: 21, bold: true });
  addBox(s, "accepted\nrotations Aₙ", 1152, 294, 110, 116, { fill: C.paper, size: 18, bold: true });
  addText(s, "Tₙ / Aₙ", 910, 440, 220, 42, { size: 29, bold: true, align: "center" });

  addBox(s, "不是平均每個 unit 的 ratio，而是『總時間 ÷ 總輸出』", 260, 548, 760, 72, { fill: C.darkSoft, stroke: C.line, size: 24, bold: true });
  addNote(s, [
    "D:/SII/unbordered_enumeration/benchmarks/nielsen_kernel.cpp",
    "D:/SII/unbordered_enumeration/benchmarks/enum_throughput.cpp — run_sampled",
    "D:/SII/unbordered_enumeration/benchmarks/README_methodology.md",
  ]);
}

// 11 — measurement protocol
{
  const s = presentation.slides.add();
  addHeader(s, "測量協定把機器噪音與演算法差異分開", "Benchmark protocol", 11);
  addText(s, "同一點不是只跑一次；每一輪交錯兩側，並固定在同一核心。", 72, 153, 1030, 35, { size: 20, color: C.muted });

  // timeline line first
  addLine(s, 145, 318, 990, 0, { fill: C.line, width: 4 });
  const steps = [
    ["1", "pin core", "避免 thread migration"],
    ["2", "warm-up", "第一輪不計入"],
    ["3", "interleave", "Nielsen ↔ ours"],
    ["4", "repeat × 5", "保留每輪結果"],
    ["5", "minimum", "CPU noise 單側偏慢"],
  ];
  steps.forEach((st, i) => {
    const x = 110 + i * 236;
    addCircle(s, st[0], x, 285, 66, { fill: i === 2 ? C.accentSoft : C.paper, stroke: i === 2 ? C.accent : C.line, size: 24 });
    addText(s, st[1], x - 35, 379, 136, 30, { size: 21, bold: true, align: "center" });
    addText(s, st[2], x - 55, 419, 176, 48, { size: 16, color: C.muted, align: "center" });
  });

  addBox(s, "正確性是另一條線", 96, 530, 275, 55, { fill: C.darkSoft, stroke: C.line, size: 22, bold: true });
  addArrow(s, 392, 543, 80, 28, { fill: C.line });
  addBox(s, "KMP / brute-force oracle", 500, 520, 285, 72, { fill: C.paper, size: 21, bold: true });
  addArrow(s, 808, 543, 80, 28, { fill: C.line });
  addBox(s, "所有 backend output hash 一致", 915, 520, 280, 72, { fill: C.accentSoft, stroke: C.accent, size: 20, bold: true });
  addText(s, "時間快不代表答案對；驗證不放在 timed region 裡。", 335, 625, 610, 27, { size: 18, color: C.muted, align: "center" });
  addNote(s, [
    "D:/SII/unbordered_enumeration/benchmarks/README_methodology.md — measurement protocol",
    "D:/SII/unbordered_enumeration/benchmarks/bench_common.h — pin_to_core",
    "D:/SII/unbordered_enumeration/tests/test_unborderedEnumeration.cpp",
  ]);
}

// 12 — synthesis
{
  const s = presentation.slides.add();
  addHeader(s, "方法差異可以拆成三層：生成、repetition backend、儲存方式", "整體視圖", 12);
  addText(s, "不要只看一條曲線；先確認比較的是哪一層的差異。", 72, 153, 930, 35, { size: 20, color: C.muted });

  const cols = [90, 455, 820];
  const titles = ["生成策略", "找 border 的核心", "實作與輸出"];
  titles.forEach((t, i) => addBox(s, t, cols[i], 220, 290, 58, { fill: C.ink, stroke: C.ink, size: 23, bold: true, color: C.paper }));
  const items = [
    ["Nielsen", "中心插入生成樹", "breadth-first 或 sampling"],
    ["LZ / master", "SA + LZ factors", "完整 run list"],
    ["Main–Lorentz", "divide & conquer", "coverage pruning"],
    ["NSS runs", "next-smaller suffix", "直接回報 coverage"],
    ["RotationScratch", "不改演算法", "重用所有 buffers"],
  ];
  items.forEach((row, r) => {
    const y = 300 + r * 66;
    row.forEach((v, i) => addBox(s, v, cols[i], y, 290, 48, {
      geometry: "rect", fill: r === 3 ? C.accentSoft : C.paper,
      stroke: r === 3 ? C.accent : C.faint, size: 18, bold: i === 0 || r === 3, radius: 4,
    }));
  });
  addBox(s, "Benchmark 的任務：把這三層拆開測，最後再換算成同一個『ns / output word』。", 90, 640, 1020, 48, { fill: C.darkSoft, stroke: C.line, size: 20, bold: true });
  addNote(s, [
    "D:/SII/unbordered_enumeration/src/enumeration.cc",
    "D:/SII/unbordered_enumeration/src/run_structure/repetition.cpp",
    "D:/SII/unbordered_enumeration/benchmarks/nielsen_kernel.cpp",
    "D:/SII/unbordered_enumeration/benchmarks/enum_throughput.cpp",
  ]);
}

// 13 — editable placeholder
{
  const s = presentation.slides.add();
  addHeader(s, "新數據圖表預留頁", "Appendix｜待更新", 13);
  addText(s, "此頁刻意不放舊數據；直接替換虛線框內容即可。", 72, 153, 930, 35, { size: 20, color: C.muted });

  addBox(s, "貼入主圖\n建議：ns / output word vs n\nNSS・Main–Lorentz・Nielsen", 78, 218, 750, 380, {
    fill: C.paper, stroke: C.line, dashed: true, size: 25, bold: true,
  });
  addBox(s, "重點結論\n\n• crossover 區間\n• 測試設定 σ / samples\n• round-to-round spread", 862, 218, 330, 235, {
    fill: C.paper, stroke: C.line, dashed: true, size: 20,
  });
  addBox(s, "方法註記\n\n請清楚區分：\nshipped Nielsen / tuned Nielsen\nfull enumeration / sampled estimator", 862, 478, 330, 120, {
    fill: C.warnSoft, stroke: C.warn, size: 17, color: C.warn,
  });
  addText(s, "建議保留對數座標、共同單位與樣本數，避免只比較原始總時間。", 150, 632, 930, 30, { size: 18, bold: true, color: C.accent, align: "center" });
  addNote(s, [
    "Placeholder only — replace with the user's new benchmark results.",
  ]);
}

await fs.mkdir(PREVIEW_DIR, { recursive: true });
for (const [index, slide] of presentation.slides.items.entries()) {
  const png = await presentation.export({ slide, format: "png", scale: 1 });
  await fs.writeFile(path.join(PREVIEW_DIR, `slide-${String(index + 1).padStart(2, "0")}.png`), new Uint8Array(await png.arrayBuffer()));
  const layout = await slide.export({ format: "layout" });
  await fs.writeFile(path.join(PREVIEW_DIR, `slide-${String(index + 1).padStart(2, "0")}.layout.json`), await layout.text());
}

const montage = await presentation.export({ format: "webp", montage: true, scale: 1 });
await fs.writeFile(path.join(PREVIEW_DIR, "montage.webp"), new Uint8Array(await montage.arrayBuffer()));
const pptx = await PresentationFile.exportPptx(presentation);
await pptx.save(OUT);
console.log(OUT);

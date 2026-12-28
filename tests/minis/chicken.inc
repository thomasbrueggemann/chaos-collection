static void testMiniChicken() {
  // a person who simply runs at the nearest chicken catches plenty; whoever dozes gets none (one at most, when somebody pushes them into the fox) and is last
  int all = 0; for (int n = 0; n < 6; n++) {
    Game g = miniGame(20 + n, 1, Ctl::Human); miniStart(g, MiniKind::Chicken); PadFrame none; int heads = 0;
    while (g.mini.ph != MiniPh::Result) {
      PadFrame f; const MiniRunner& r = g.mini.r[0]; const MiniChickenState& s = g.mini.chicken;
      if (g.mini.ph == MiniPh::Play) { float bd = 1e9f; V3 to{}; for (const MiniHen& h : s.hen) if (h.on && h.p.y < 3.f && distXZ(h.p, r.p) < bd) { bd = distXZ(h.p, r.p); to = normXZ(h.p - r.p); } f.sx = -to.x; f.sy = to.z; }
      g.setInput(0, f); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear();
      for (const MiniHen& h : s.hen) CHECK(finite3(h.p) && lenXZ(h.p) < MINI_R && h.p.y >= 0.f);
    }
    const MiniChickenState& s = g.mini.chicken; for (int i = 0; i < MINI_RUNNERS; i++) { int gn = 0; for (int k = 0; k < 64; k++) gn += s.gold[i] >> k & 1; CHECK((int)g.mini.r[i].score == s.n[i] + 2 * gn); heads += s.n[i]; all += gn; }      // every point sits on a head, golden ones count triple
    CHECK(s.n[0] >= 6); CHECK(s.n[1] <= 1 && g.mini.r[1].place == 4); CHECK(g.mini.r[0].place < 4); CHECK(s.rush); CHECK(heads > 20);
  }
  CHECK(all >= 6);
}

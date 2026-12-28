// steering by hand: keep to lane x, dive now and then
static PadFrame slideHands(const Game& g, int i, bool inside, bool dive) {
  PadFrame f; const MiniRunner& r = g.mini.r[i]; if (g.mini.ph != MiniPh::Play || r.done) return f;
  const float c = slideAt(g.mini.slide, r.p.z + 3.f).curv, x = !inside ? 0.f : c > 0.02f ? -2.8f : c < -0.02f ? 2.8f : 0.f;
  f.sx = clampf((x - r.p.x) * 0.8f - c * 5.f, -1.f, 1.f); if (dive) for (int j = 0; j < 4; j++) if (j != i) { const float dz = g.mini.r[j].p.z - r.p.z; if (dz > 0.5f && dz < 4.f && std::fabs(g.mini.r[j].p.x - r.p.x) < 1.f) f.a = (int)(g.mini.T * 10.f) & 1; }
  return f;
}
static void testMiniSlide() {
  PadFrame none;
  // the slide itself: smooth, always downhill, ends above the pool, and never comes too close to itself
  for (int n = 0; n < 24; n++) {
    Game g = miniGame(900 + n, 1 + n % SHIFT_COUNT); miniStart(g, MiniKind::Slide); const MiniSlideState& s = g.mini.slide; CHECK(s.things > 20); CHECK(s.lips == 2); CHECK(s.loop1 > s.loop0 + 60.f);
    for (int i = 1; i < SLIDE_N; i++) { CHECK(std::fabs(Vector3Distance(s.c[i], s.c[i - 1]) - 1.f) < 0.02f); CHECK(s.c[i].y <= s.c[i - 1].y + 1e-3f); CHECK(std::fabs(s.curv[i] - s.curv[i - 1]) < 0.03f); CHECK(std::fabs(s.curv[i]) < 0.095f); }
    float close = 1e9f; for (int i = 0; i < SLIDE_N; i += 2) for (int j = i + 30; j < SLIDE_N; j += 2) if (std::fabs(s.c[i].y - s.c[j].y) < 7.f) close = std::min(close, distXZ(s.c[i], s.c[j]));
    if (close < 12.f) std::printf("slide %d comes within %.1f m of itself\n", n, close); CHECK(close >= 12.f);
    CHECK(s.c[SLIDE_LEN].y > 30.f);
    for (float z = 5.f; z < 350.f; z += 7.3f) { const SlideFrame f = slideAt(s, z); CHECK(std::fabs(Vector3DotProduct(f.f, f.r)) < 1e-3f && std::fabs(Vector3DotProduct(f.f, f.n)) < 1e-3f && std::fabs(Vector3Length(f.n) - 1.f) < 1e-3f); }
  }
  // it goes by itself; the inside of the curves is faster than the middle; nobody ever leaves the slide; everybody who steers gets there
  int inside = 0, dives = 0;
  for (int n = 0; n < 16; n++) {
    Game g = miniGame(930 + n, 1, Ctl::Human); miniStart(g, MiniKind::Slide); bool ok = true;
    for (int i = 0; i < 60 * 90 && g.mini.ph != MiniPh::Result; i++) {
      g.setInput(0, slideHands(g, 0, true, true)); g.setInput(1, n % 2 ? none : slideHands(g, 1, false, false)); g.step(tune::SIM_DT);
      for (const Event& e : g.events) dives += e.k == EvKind::Pop && e.text == "WIPEOUT!"; g.events.clear();
      for (const MiniRunner& r : g.mini.r) ok &= finite3(r.p) && (r.p.z >= SLIDE_LEN || (std::fabs(r.p.x) <= SLIDE_HW + 0.01f && r.p.y >= -0.01f)) && r.p.y >= -SLIDE_POOL - 1.5f && r.p.y < 9.f;
    }
    CHECK(ok); CHECK(g.mini.ph == MiniPh::Result); CHECK(g.mini.r[0].done); CHECK(g.mini.r[0].doneT > 15.f && g.mini.r[0].doneT < 32.f); CHECK(g.mini.r[1].p.z > 250.f);     // hands off: slow, but down it goes
    inside += g.mini.r[0].place < g.mini.r[1].place;
  }
  CHECK(inside >= 11); CHECK(dives >= 4);
}

static void testMiniPaint() {
  // the score is the number of squares one owns right now, everybody's together never more than there are
  int cells = 0; for (int k = 0; k < MINI_MAT * MINI_MAT; k++) cells += miniCellOn(k); CHECK(cells > 150 && cells <= 250);
  auto count = [](const Game& g, int i) { int n = 0; for (unsigned char o : g.mini.paint.own) n += o == i + 1; return n; };
  { Game g = miniGame(31, 1, Ctl::Human); miniStart(g, MiniKind::Paint); PadFrame none, f; int step = 0;
    while (g.mini.ph != MiniPh::Result) {      // one runs in wide circles, the other dozes
      const float a = step++ * 0.02f; f.sx = std::cos(a); f.sy = std::sin(a); g.setInput(0, g.mini.ph == MiniPh::Play ? f : none); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear();
      if (step % 30 == 0) { int sum = 0; for (int i = 0; i < MINI_RUNNERS; i++) { CHECK(count(g, i) == g.mini.paint.n[i]); if (g.mini.ph == MiniPh::Play) CHECK((int)g.mini.r[i].score == count(g, i) || g.mini.T == 0); sum += count(g, i); } CHECK(sum <= cells); }
    }
    CHECK(g.mini.r[1].place == 4); CHECK(g.mini.r[0].score > g.mini.r[1].score); CHECK(g.mini.paint.rush); }
  // alone on the mat: running paints, painting over takes a square away, dashing paints wider, a bucket makes a splat
  { Game g = miniGame(32, 1, Ctl::Human); miniStart(g, MiniKind::Paint); PadFrame none, right, dash; right.sx = 1.f; dash.sx = 1.f; dash.a = true;
    auto step = [&](const PadFrame& p) { g.setInput(0, p); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear(); }; while (g.mini.ph != MiniPh::Play) step(none);
    MiniGame& m = g.mini; for (int j = 1; j < MINI_RUNNERS; j++) m.r[j].on = false; const int mid = MINI_MAT * MINI_MAT / 2;
    auto wipe = [&](int who) { for (int k = 0; k < MINI_MAT * MINI_MAT; k++) m.paint.own[k] = miniCellOn(k) ? (unsigned char)who : 0; for (int& n : m.paint.n) n = 0; if (who) m.paint.n[who - 1] = cells; m.paint.next = 99.f; m.r[0].p = m.r[0].pp = v3(5.f, 0, 0); m.r[0].v = v3(); m.r[0].dashCd = 0; };
    wipe(3); for (int i = 0; i < 20; i++) step(right); const int walked = m.paint.n[0]; CHECK(walked >= 3); CHECK(m.paint.n[2] == cells - walked);
    wipe(3); step(none); for (int i = 0; i < 20; i++) step(dash); CHECK(m.paint.n[0] > walked + 3);
    wipe(3); m.r[0].p = m.r[0].pp = v3(); m.paint.b[0] = MiniBucket{}; m.paint.b[0].on = true; step(none); CHECK(!m.paint.b[0].on); CHECK(m.paint.n[0] > 15); CHECK(m.paint.own[mid] == 1); }
}

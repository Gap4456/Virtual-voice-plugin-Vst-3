// Fixed 1024 x 440 Oskyn panel. Each bank has its own baked background.
struct Editor final : IPlugView {
  LIFE Plug *p;
  HWND win = nullptr;
  int drag = -1, start = 0;
  double initial = 0;
  int order[7] = {0, 1, 2, 3, 7, 8, 9};
  Editor(Plug *a) : p(a) { p->addRef(); }
  ~Editor() {
    removed();
    p->release();
  }
  R queryInterface(const TUID iid, void **o) override {
    *o = nullptr;
    if (!IS(FUnknown) && !IS(IPlugView))
      return kNoInterface;
    *o = this;
    addRef();
    return kResultOk;
  }
  R isPlatformTypeSupported(FIDString t) override {
    return t && !strcmp(t, "HWND") ? kResultOk : kResultFalse;
  }
  R attached(void *parent, FIDString t) override {
    if (!parent || isPlatformTypeSupported(t) || win)
      return kResultFalse;
    win = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_NOTIFY,
                          0, 0, 1024, 440, (HWND)parent, nullptr,
                          GetModuleHandleW(nullptr), nullptr);
    if (!win)
      return kResultFalse;
    SetWindowLongPtrW(win, GWLP_USERDATA, (LONG_PTR)this);
    SetWindowLongPtrW(win, GWLP_WNDPROC, (LONG_PTR)proc);
    SetTimer(win, 1, 66, nullptr);
    return kResultOk;
  }
  void finish() {
    if (drag >= 0 && p->handler)
      p->handler->endEdit(drag);
    drag = -1;
  }
  R removed() override {
    finish();
    if (win) {
      DestroyWindow(win);
      win = nullptr;
    }
    return kResultOk;
  }
  R getSize(ViewRect *r) override {
    *r = ViewRect(0, 0, 1024, 440);
    return kResultOk;
  }
  R onSize(ViewRect *) override { return kResultOk; }
  R onFocus(TBool) override { return kResultOk; }
  R setFrame(IPlugFrame *) override { return kResultOk; }
  R canResize() override { return kResultFalse; }
  R checkSizeConstraint(ViewRect *r) override { return getSize(r); }
  R onWheel(float) override { return kResultFalse; }
  R onKeyDown(char16, int16, int16) override { return kResultFalse; }
  R onKeyUp(char16, int16, int16) override { return kResultFalse; }
  int value(int i) { return int(round(steps(i) * p->ui[i])); }
  void edit(int i, double x, bool once = true) {
    x = round(std::clamp(x, 0., 1.) * steps(i)) / steps(i);
    p->setParamNormalized(i, x);
    if (auto h = p->handler) {
      if (once)
        h->beginEdit(i);
      h->performEdit(i, x);
      if (once)
        h->endEdit(i);
    }
    InvalidateRect(win, nullptr, FALSE);
  }
  void mouse(int x, int y) {
    if (x >= 698 && x < 960 && y > 65 && y < 216) {
      int dir = x < 828 ? -1 : 1;
      int b = value(10), q = value(11);
      if (y > 142) {
        b = (b + dir + 4) % 4;
        edit(10, b / 3.);
        if (b == 3)
          q = 3;
        else if (b != 1 && q == 6)
          q = 0;
      } else {
        int count = b == 1 ? 7 : 6;
        q = (q + dir + count) % count;
      }
      edit(11, q / 6.);
      auto a = patchesV[b == 3 && q == 3 ? 7 : q];
      for (int i = 0; i < 6; i++)
        edit(i, (a[i] - (i == 1)) / double(steps(i)));
      return;
    }
    if (y < 122 || y > 389)
      return;
    if (x >= 40 && x < 590)
      drag = order[(x - 40) / 79];
    else if (x >= 650 && x < 1010 && y >= 258)
      drag = 4 + (x - 650) / 120;
    if (drag < 0)
      return;
    SetCapture(win);
    start = y;
    initial = p->ui[drag];
    if (p->handler)
      p->handler->beginEdit(drag);
    move(y);
  }
  void move(int y) {
    if (drag >= 0)
      edit(drag,
           drag >= 4 && drag <= 6 ? initial + (start - y) / 200.
                                  : (356 - y) / 202.,
           false);
  }
  void paint(HDC target) {
    HDC dc = CreateCompatibleDC(target);
    auto bmp = CreateCompatibleBitmap(target, 1024, 440);
    auto old = SelectObject(dc, bmp);
    BITMAPINFO bi{};
    auto &h = bi.bmiHeader;
    h.biSize = sizeof h;
    h.biWidth = 1024;
    h.biHeight = -440;
    h.biPlanes = 1;
    h.biBitCount = 24;
    int b = value(10), q = value(11);
    SetDIBitsToDevice(dc, 0, 0, 1024, 440, 0, 0, 0, 440,
                      hskin + b * 1024 * 440 * 3, &bi, DIB_RGB_COLORS);
    auto pen = CreatePen(PS_SOLID, 4, RGB(17, 17, 40));
    auto brush = CreateSolidBrush(RGB(236, 238, 86));
    auto op = SelectObject(dc, pen), ob = SelectObject(dc, brush);
    for (int i = 0; i < 7; i++) {
      int x = 79 + 79 * i, y = 356 - int(202 * p->ui[order[i]]);
      RoundRect(dc, x - 32, y - 13, x + 32, y + 13, 5, 5);
    }
    for (int i = 0; i < 3; i++) {
      int x = 709 + i * 120, y = 318;
      POINT pts[80];
      for (int j = 0; j < 80; j++) {
        double a = tau * j / 80, r = 47 + 3 * cos(a * 8);
        pts[j] = {LONG(x + r * cos(a)), LONG(y + r * sin(a))};
      }
      Polygon(dc, pts, 80);
      double a = tau * (.375 + .75 * p->ui[i + 4]);
      MoveToEx(dc, x + 28 * cos(a), y + 28 * sin(a), nullptr);
      LineTo(dc, x + 48 * cos(a), y + 48 * sin(a));
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(177, 255, 140));
    auto font = CreateFontA(-21, 0, 0, 0, 700, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, "Segoe UI");
    auto of = SelectObject(dc, font);
    char label[80];
    if (drag >= 0)
      sprintf(label, "%s  %d", names[drag], value(drag) + (drag == 1));
    auto line = [&](int y, const char *s) {
      RECT r{720, y - 23, 936, y + 23};
      DrawTextA(dc, s, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    };
    line(106, drag >= 0          ? label
              : b == 3 && q == 3 ? "Dead Space 2"
                                 : patches[q]);
    line(182, banks[b]);
    BitBlt(target, 0, 0, 1024, 440, dc, 0, 0, SRCCOPY);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    SelectObject(dc, of);
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteObject(pen);
    DeleteObject(brush);
    DeleteObject(bmp);
    DeleteDC(dc);
  }
  static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) {
    auto self = (Editor *)GetWindowLongPtrW(w, GWLP_USERDATA);
    if (self)
      switch (m) {
      case WM_ERASEBKGND:
        return 1;
      case WM_PAINT: {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(w, &ps);
        self->paint(dc);
        EndPaint(w, &ps);
        return 0;
      }
      case WM_TIMER:
        InvalidateRect(w, nullptr, FALSE);
        return 0;
      case WM_LBUTTONDOWN:
        self->mouse(short(LOWORD(l)), short(HIWORD(l)));
        return 0;
      case WM_MOUSEMOVE:
        self->move(short(HIWORD(l)));
        return 0;
      case WM_LBUTTONUP:
        ReleaseCapture();
        self->finish();
        return 0;
      case WM_CAPTURECHANGED:
        self->finish();
        return 0;
      case WM_NCDESTROY:
        self->win = nullptr;
        break;
      }
    return DefWindowProcW(w, m, a, l);
  }
};
IPlugView *Plug::createView(FIDString name) {
  return name && !strcmp(name, "editor") ? new Editor(this) : nullptr;
}

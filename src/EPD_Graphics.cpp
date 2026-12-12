#include "EPD_Graphics.h"
#include "EPD_Font5x8.h"
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>

// ============================================================================
// Sequência de inicialização (igual à demo da Waveshare): comando, nº de bytes, dados
// ============================================================================
static const uint8_t INIT_SEQUENCE[] = {
  0xAA, 6, 0x49, 0x55, 0x20, 0x08, 0x09, 0x18,  // CMDH
  0x01, 6, 0x3F, 0x00, 0x32, 0x2A, 0x0E, 0x2A,
  0x00, 2, 0x5F, 0x69,
  0x03, 4, 0x00, 0x54, 0x00, 0x44,
  0x05, 4, 0x40, 0x1F, 0x1F, 0x2C,
  0x06, 4, 0x6F, 0x1F, 0x1F, 0x22,
  0x08, 4, 0x6F, 0x1F, 0x1F, 0x22,
  0x13, 2, 0x00, 0x04,                          // IPC
  0x30, 1, 0x3C,
  0x41, 1, 0x00,                                // TSE
  0x50, 1, 0x3F,
  0x60, 2, 0x02, 0x00,
  0x61, 4, 0x03, 0x20, 0x01, 0xE0,              // resolução 800x480
  0x82, 1, 0x1E,
  0x84, 1, 0x00,
  0x86, 1, 0x00,                                // AGID
  0xE3, 1, 0x2F,
  0xE0, 1, 0x00,                                // CCSET
  0xE6, 1, 0x00,                                // TSSET
};

static portMUX_TYPE s_updateMux = portMUX_INITIALIZER_UNLOCKED;

// ============================================================================
// Construção / inicialização
// ============================================================================
EPD_Graphics::EPD_Graphics(int8_t sck, int8_t mosi, int8_t cs, int8_t dc,
                           int8_t rst, int8_t busy, uint32_t spiFrequency)
  : Adafruit_GFX(PANEL_WIDTH, PANEL_HEIGHT),
    _spi(HSPI),
    _spiSettings(spiFrequency, MSBFIRST, SPI_MODE0),
    _sck(sck), _mosi(mosi), _cs(cs), _dc(dc), _rst(rst), _busy(busy) {
  textcolor = textbgcolor = EPD_BLACK;  // texto transparente por padrão
  wrap = false;                         // como na versão anterior: corta, não quebra
}

EPD_Graphics::~EPD_Graphics() {
  end();
}

bool EPD_Graphics::begin() {
  if (!_buffer) {
    if (psramFound()) {
      _buffer = (uint8_t *)heap_caps_malloc(BUFFER_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (!_buffer) {
      _buffer = (uint8_t *)heap_caps_malloc(BUFFER_SIZE, MALLOC_CAP_8BIT);
    }
    if (!_buffer) {
      EPD_LOG("EPD_Graphics: sem memória para o buffer (%u bytes)\n", (unsigned)BUFFER_SIZE);
      return false;
    }
  }
  fillScreen(EPD_WHITE);

  if (!_hwStarted) {
    pinMode(_cs, OUTPUT);
    pinMode(_dc, OUTPUT);
    pinMode(_rst, OUTPUT);
    pinMode(_busy, INPUT);
    digitalWrite(_cs, HIGH);
    _spi.begin(_sck, -1, _mosi, -1);
    _hwStarted = true;
  }

  if (!initPanel()) {
    EPD_LOG("EPD_Graphics: o painel não respondeu (BUSY)\n");
    return false;
  }
  EPD_LOG("EPD_Graphics: pronto (buffer em %s)\n",
          esp_ptr_external_ram(_buffer) ? "PSRAM" : "RAM interna");
  return true;
}

void EPD_Graphics::end() {
  if (_hwStarted) {
    sleepDisplay();
    _spi.end();
    _hwStarted = false;
  }
  if (_buffer) {
    heap_caps_free(_buffer);
    _buffer = nullptr;
  }
}

// ============================================================================
// Comunicação com o painel
// ============================================================================
void EPD_Graphics::hardwareReset() {
  digitalWrite(_rst, HIGH);
  delay(20);
  digitalWrite(_rst, LOW);
  delay(1);
  digitalWrite(_rst, HIGH);
  delay(20);
}

bool EPD_Graphics::waitBusyPin(uint32_t timeoutMs) {
  uint32_t start = millis();
  while (!digitalRead(_busy)) {  // BUSY em nível baixo = ocupado
    if (millis() - start > timeoutMs) return false;
    delay(1);
  }
  return true;
}

void EPD_Graphics::sendCommand(uint8_t cmd) {
  _spi.beginTransaction(_spiSettings);
  digitalWrite(_dc, LOW);
  digitalWrite(_cs, LOW);
  _spi.transfer(cmd);
  digitalWrite(_cs, HIGH);
  _spi.endTransaction();
}

void EPD_Graphics::sendData(uint8_t data) {
  sendData(&data, 1);
}

void EPD_Graphics::sendData(const uint8_t *data, size_t len) {
  _spi.beginTransaction(_spiSettings);
  digitalWrite(_dc, HIGH);
  digitalWrite(_cs, LOW);
  _spi.writeBytes(data, len);
  digitalWrite(_cs, HIGH);
  _spi.endTransaction();
}

bool EPD_Graphics::initPanel() {
  hardwareReset();
  delay(20);  // como na demo da Waveshare: espera antes de ler o BUSY
  if (!waitBusyPin(1000)) {
    _panelReady = false;
    return false;
  }
  size_t i = 0;
  while (i < sizeof(INIT_SEQUENCE)) {
    uint8_t cmd = INIT_SEQUENCE[i++];
    uint8_t len = INIT_SEQUENCE[i++];
    sendCommand(cmd);
    sendData(&INIT_SEQUENCE[i], len);
    i += len;
  }
  _panelReady = true;
  return true;
}

// ============================================================================
// Atualização da tela
// ============================================================================
bool EPD_Graphics::startRefresh() {
  if (!_panelReady && !initPanel()) return false;
  EPD_LOG("EPD_Graphics: enviando frame\n");
  sendCommand(0x10);
  sendData(_buffer, BUFFER_SIZE);
  return true;
}

void EPD_Graphics::finishRefresh() {
  bool ok = true;
  sendCommand(0x04);  // POWER_ON
  ok &= waitBusyPin(EPD_BUSY_TIMEOUT_MS);
  sendCommand(0x12);  // DISPLAY_REFRESH
  sendData(0x00);
  ok &= waitBusyPin(EPD_BUSY_TIMEOUT_MS);
  sendCommand(0x02);  // POWER_OFF
  sendData(0x00);
  ok &= waitBusyPin(EPD_BUSY_TIMEOUT_MS);
  if (!ok) {
    EPD_LOG("EPD_Graphics: tempo esgotado esperando o painel\n");
    _panelReady = false;  // força reset + init no próximo display()
  }
  EPD_LOG("EPD_Graphics: refresh concluído\n");
  _lastRefreshOk = ok;
  _updating = false;
}

void EPD_Graphics::refreshTask(void *arg) {
  static_cast<EPD_Graphics *>(arg)->finishRefresh();
  vTaskDelete(nullptr);
}

bool EPD_Graphics::update() {
  if (!_buffer || !_hwStarted) return false;

  portENTER_CRITICAL(&s_updateMux);
  bool alreadyUpdating = _updating;
  _updating = true;
  portEXIT_CRITICAL(&s_updateMux);
  if (alreadyUpdating) return false;

  // O envio do buffer é feito aqui (rápido); depois o buffer está livre.
  if (!startRefresh()) {
    _lastRefreshOk = false;
    _updating = false;
    return false;
  }
  // A parte demorada (~30 s) roda em segundo plano.
  if (xTaskCreate(refreshTask, "EPD_Refresh", 3072, this, 1, nullptr) != pdPASS) {
    finishRefresh();  // sem memória para a task: faz aqui mesmo
    return _lastRefreshOk;
  }
  return true;
}

bool EPD_Graphics::displayBlocking() {
  if (!update()) return false;
  return waitForUpdate(3 * EPD_BUSY_TIMEOUT_MS + 1000);
}

bool EPD_Graphics::waitForUpdate(uint32_t timeoutMs) {
  uint32_t start = millis();
  while (_updating) {
    if (millis() - start > timeoutMs) return false;
    delay(10);
  }
  return _lastRefreshOk;
}

void EPD_Graphics::sleepDisplay() {
  if (!_hwStarted) return;
  waitForUpdate(3 * EPD_BUSY_TIMEOUT_MS + 1000);
  sendCommand(0x07);  // DEEP_SLEEP
  sendData(0xA5);
  delay(10);
  digitalWrite(_rst, LOW);
  _panelReady = false;
}

// ============================================================================
// Buffer: 2 pixels por byte, pixel par no nibble alto
// ============================================================================
inline void EPD_Graphics::setPhysicalPixel(int16_t x, int16_t y, uint8_t color) {
  uint8_t *p = &_buffer[((size_t)y * PANEL_WIDTH + x) >> 1];
  if (x & 1) *p = (*p & 0xF0) | color;
  else       *p = (*p & 0x0F) | (color << 4);
}

void EPD_Graphics::drawPixel(int16_t x, int16_t y, uint16_t color) {
  if (!_buffer || x < 0 || y < 0 || x >= _width || y >= _height) return;
  int16_t t;
  switch (rotation) {
    case 1: t = x; x = WIDTH - 1 - y; y = t; break;
    case 2: x = WIDTH - 1 - x; y = HEIGHT - 1 - y; break;
    case 3: t = x; x = y; y = HEIGHT - 1 - t; break;
  }
  setPhysicalPixel(x, y, color & 0x0F);
}

uint8_t EPD_Graphics::getPixel(int16_t x, int16_t y) const {
  if (!_buffer || x < 0 || y < 0 || x >= _width || y >= _height) return EPD_WHITE;
  int16_t t;
  switch (rotation) {
    case 1: t = x; x = WIDTH - 1 - y; y = t; break;
    case 2: x = WIDTH - 1 - x; y = HEIGHT - 1 - y; break;
    case 3: t = x; x = y; y = HEIGHT - 1 - t; break;
  }
  uint8_t b = _buffer[((size_t)y * PANEL_WIDTH + x) >> 1];
  return (x & 1) ? (b & 0x0F) : (b >> 4);
}

void EPD_Graphics::fillScreen(uint16_t color) {
  if (!_buffer) return;
  uint8_t c = color & 0x0F;
  memset(_buffer, (c << 4) | c, BUFFER_SIZE);
}

// Retângulo em coordenadas físicas, já recortado: preenche linha a linha,
// usando memset nos bytes inteiros e ajustando só os nibbles das pontas.
void EPD_Graphics::fillPhysicalRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color) {
  const uint8_t both = (color << 4) | color;
  for (int16_t row = y; row < y + h; row++) {
    uint8_t *line = &_buffer[(size_t)row * (PANEL_WIDTH / 2)];
    int16_t x0 = x, x1 = x + w - 1;
    if (x0 & 1) {  // começa num nibble baixo
      line[x0 >> 1] = (line[x0 >> 1] & 0xF0) | color;
      x0++;
    }
    if (x0 <= x1 && !(x1 & 1)) {  // termina num nibble alto
      line[x1 >> 1] = (line[x1 >> 1] & 0x0F) | (color << 4);
      x1--;
    }
    if (x0 <= x1) memset(&line[x0 >> 1], both, (x1 - x0 + 1) >> 1);
  }
}

void EPD_Graphics::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  if (!_buffer) return;
  if (w < 0) { x += w + 1; w = -w; }
  if (h < 0) { y += h + 1; h = -h; }
  // Recorte em coordenadas lógicas
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > _width) w = _width - x;
  if (y + h > _height) h = _height - y;
  if (w <= 0 || h <= 0) return;

  uint8_t c = color & 0x0F;
  switch (rotation) {
    case 0: fillPhysicalRect(x, y, w, h, c); break;
    case 1: fillPhysicalRect(WIDTH - y - h, x, h, w, c); break;
    case 2: fillPhysicalRect(WIDTH - x - w, HEIGHT - y - h, w, h, c); break;
    case 3: fillPhysicalRect(y, HEIGHT - x - w, h, w, c); break;
  }
}

void EPD_Graphics::drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
  fillRect(x, y, w, 1, color);
}

void EPD_Graphics::drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
  fillRect(x, y, 1, h, color);
}

// ============================================================================
// Texto
// ============================================================================

// Decomposição de 0xC0-0xFF em letra base + acento, para fontes GFX sem acentos.
// Acentos: 1 agudo, 2 grave, 3 circunflexo, 4 til, 5 trema, 6 cedilha, 7 anel.
static const char ACCENT_BASE[] = "AAAAAA?CEEEEIIIIDNOOOOOxOUUUUY?s"
                                  "aaaaaa?ceeeeiiiidnooooo?ouuuuy?y";
static const char ACCENT_MARK[] = "21345706213521350421345002135100"
                                  "21345706213521350421345002135105";

// Substitutos ASCII para 0xA0-0xBF quando a fonte GFX não tem o símbolo.
static const char SYMBOL_FALLBACK[] = " !c##Y|S\"ca\"--r-o+23'u..,1o\"????";  // 0xA0..0xBF (32)

// Reduz um codepoint Unicode ao que a biblioteca sabe desenhar (<= 0xFF).
static uint16_t normalizeCodepoint(uint32_t cp) {
  if (cp < 0x80 || (cp >= 0xA0 && cp <= 0xFF)) return cp;
  switch (cp) {
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2212:
      return '-';
    case 0x2018: case 0x2019: case 0x201A: case 0x2032:
      return '\'';
    case 0x201C: case 0x201D: case 0x201E: case 0x2033:
      return '"';
    case 0x2022: case 0x2027:
      return 0xB7;  // ·
    case 0x2026:
      return '.';
  }
  return '?';
}

// Decodifica o próximo codepoint de uma string UTF-8 (para medir texto).
static uint16_t nextCodepoint(const char *&p) {
  uint8_t c = (uint8_t)*p++;
  uint8_t extra;
  uint32_t cp;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
  else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
  else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
  else return c >= 0xA0 ? c : '?';  // byte solto: trata como Latin-1
  while (extra--) {
    if (((uint8_t)*p & 0xC0) != 0x80) return '?';
    cp = (cp << 6) | ((uint8_t)*p++ & 0x3F);
  }
  return normalizeCodepoint(cp);
}

size_t EPD_Graphics::write(uint8_t c) {
  if (_utf8Remaining) {
    if ((c & 0xC0) == 0x80) {
      _utf8Codepoint = (_utf8Codepoint << 6) | (c & 0x3F);
      if (--_utf8Remaining == 0) drawCodepoint(normalizeCodepoint(_utf8Codepoint));
      return 1;
    }
    _utf8Remaining = 0;  // sequência interrompida
    drawCodepoint('?');
  }
  if (c < 0x80) drawCodepoint(c);
  else if ((c & 0xE0) == 0xC0) { _utf8Codepoint = c & 0x1F; _utf8Remaining = 1; }
  else if ((c & 0xF0) == 0xE0) { _utf8Codepoint = c & 0x0F; _utf8Remaining = 2; }
  else if ((c & 0xF8) == 0xF0) { _utf8Codepoint = c & 0x07; _utf8Remaining = 3; }
  else drawCodepoint(c >= 0xA0 ? c : '?');
  return 1;
}

void EPD_Graphics::setCursor(int16_t x, int16_t y) {
  cursor_x = x;
  cursor_y = y;
  _lineStartX = x;
}

void EPD_Graphics::setFont(const GFXfont *f) {
  gfxFont = (GFXfont *)f;
}

void EPD_Graphics::newLine() {
  cursor_x = _lineStartX;
  cursor_y += (gfxFont ? (int16_t)gfxFont->yAdvance : 8) * textsize_y;
}

// Para fontes GFX: devolve o caractere da fonte a desenhar (0 = nenhum) e o acento.
static uint16_t resolveGfx(const GFXfont *font, uint16_t cp, uint8_t &accent) {
  const uint16_t first = font->first, last = font->last;
  accent = 0;
  if (cp >= first && cp <= last) {
    const GFXglyph &g = font->glyph[cp - first];
    if (cp == ' ' || g.width > 0 || g.xAdvance > 0) return cp;
  }
  uint16_t base = '?';
  if (cp >= 0xC0) {
    base = (uint8_t)ACCENT_BASE[cp - 0xC0];
    accent = ACCENT_MARK[cp - 0xC0] - '0';
  } else if (cp >= 0xA0) {
    base = (uint8_t)SYMBOL_FALLBACK[cp - 0xA0];
  }
  if (base != '?' && base >= first && base <= last) return base;
  accent = 0;
  return ('?' >= first && '?' <= last) ? '?' : 0;
}

int16_t EPD_Graphics::charAdvance(uint16_t cp) {
  if (!gfxFont) return 6 * textsize_x;
  uint8_t accent;
  uint16_t c = resolveGfx(gfxFont, cp, accent);
  if (!c) return 0;
  return gfxFont->glyph[c - gfxFont->first].xAdvance * textsize_x;
}

void EPD_Graphics::drawCodepoint(uint16_t cp) {
  if (cp == '\n') { newLine(); return; }
  if (cp < 0x20) return;  // '\r' e outros controles

  if (!gfxFont) {
    if (wrap && cursor_x + 6 * textsize_x > _width) newLine();
    drawChar5x8(cursor_x, cursor_y, cp);
    cursor_x += 6 * textsize_x;
    return;
  }

  uint8_t accent;
  uint16_t c = resolveGfx(gfxFont, cp, accent);
  if (!c) return;
  const GFXglyph &g = gfxFont->glyph[c - gfxFont->first];
  if (wrap && cursor_x + ((int16_t)g.xOffset + g.width) * textsize_x > _width) newLine();

  int16_t clipTop = INT16_MIN;
  if (accent && c == 'i') {
    // "i" sem o pingo: corta tudo acima da altura do "x"
    uint16_t xc = 'x';
    if (xc >= gfxFont->first && xc <= gfxFont->last) {
      clipTop = cursor_y + gfxFont->glyph[xc - gfxFont->first].yOffset * textsize_y;
    }
  }
  drawGfxGlyph(cursor_x, cursor_y, c, clipTop);
  if (accent) drawAccent(cursor_x, cursor_y, c, accent);
  cursor_x += g.xAdvance * textsize_x;
}

void EPD_Graphics::drawChar5x8(int16_t x, int16_t y, uint16_t cp) {
  uint16_t index;
  if (cp >= 0x20 && cp <= 0x7E) index = cp - 0x20;
  else if (cp >= 0xA0 && cp <= 0xFF) index = 95 + (cp - 0xA0);
  else index = '?' - 0x20;

  const uint8_t sx = textsize_x, sy = textsize_y;
  const bool opaque = textbgcolor != textcolor;
  for (uint8_t col = 0; col < 6; col++) {
    uint8_t bits = col < 5 ? EPD_FONT5X8[index][col] : 0;  // coluna 6 = espaço
    for (uint8_t row = 0; row < 8; row++, bits >>= 1) {
      uint16_t color;
      if (bits & 1) color = textcolor;
      else if (opaque) color = textbgcolor;
      else continue;
      if (sx == 1 && sy == 1) drawPixel(x + col, y + row, color);
      else fillRect(x + col * sx, y + row * sy, sx, sy, color);
    }
  }
}

void EPD_Graphics::drawGfxGlyph(int16_t x, int16_t y, uint8_t c, int16_t clipTopY) {
  const GFXglyph &g = gfxFont->glyph[c - gfxFont->first];
  const uint8_t *bitmap = gfxFont->bitmap + g.bitmapOffset;
  const uint8_t sx = textsize_x, sy = textsize_y;
  uint8_t bits = 0, bit = 0;
  for (uint8_t yy = 0; yy < g.height; yy++) {
    int16_t py = y + (g.yOffset + yy) * sy;
    for (uint8_t xx = 0; xx < g.width; xx++) {
      if (!(bit++ & 7)) bits = *bitmap++;
      if ((bits & 0x80) && py >= clipTopY) {
        int16_t px = x + (g.xOffset + xx) * sx;
        if (sx == 1 && sy == 1) drawPixel(px, py, textcolor);
        else fillRect(px, py, sx, sy, textcolor);
      }
      bits <<= 1;
    }
  }
}

// Desenha o acento sobre (ou a cedilha sob) a letra base já desenhada.
void EPD_Graphics::drawAccent(int16_t x, int16_t y, uint8_t base, uint8_t accent) {
  const GFXfont *f = gfxFont;
  auto glyphOf = [f](uint16_t c) -> const GFXglyph * {
    return (c >= f->first && c <= f->last) ? &f->glyph[c - f->first] : nullptr;
  };
  const GFXglyph *g = glyphOf(base);
  if (!g) return;
  const int16_t sx = textsize_x, sy = textsize_y;

  // Tamanho do acento proporcional à largura do "o" da fonte
  const GFXglyph *ref = glyphOf('o');
  int16_t refW = (ref ? ref->width : g->width) * sx;
  int16_t u = max<int16_t>(1, refW / 5);
  int16_t th = max<int16_t>(1, (u + 1) / 2);   // espessura

  int16_t left = x + g->xOffset * sx;
  int16_t cx = left + (g->width * sx) / 2;
  int16_t top = y + g->yOffset * sy;
  if (base == 'i') {
    const GFXglyph *gx = glyphOf('x');
    if (gx) top = y + gx->yOffset * sy;
  }
  int16_t bottom = y + (g->yOffset + g->height) * sy;
  int16_t ab = top - max<int16_t>(1, u / 2) - 1;  // linha de baixo do acento
  int16_t at = ab - 2 * u + 1;                     // linha de cima do acento
  uint16_t c = textcolor;

  auto thickLine = [&](int16_t x0, int16_t y0, int16_t x1, int16_t y1, bool vertical) {
    for (int16_t i = 0; i < th; i++) {
      if (vertical) drawLine(x0, y0 + i, x1, y1 + i, c);
      else drawLine(x0 + i, y0, x1 + i, y1, c);
    }
  };

  switch (accent) {
    case 1:  // agudo
      thickLine(cx - u, ab, cx + u - th + 1, at, false);
      break;
    case 2:  // grave
      thickLine(cx + u - th + 1, ab, cx - u, at, false);
      break;
    case 3: {  // circunflexo
      int16_t hw = u + u / 2 + 1;
      thickLine(cx - hw, ab - th + 1, cx, at, true);
      thickLine(cx, at, cx + hw, ab - th + 1, true);
      break;
    }
    case 4: {  // til
      int16_t hw = 2 * u;
      int16_t hy = ab - th + 1;
      thickLine(cx - hw, hy, cx - hw / 2, at, true);
      thickLine(cx - hw / 2, at, cx + hw / 2, hy, true);
      thickLine(cx + hw / 2, hy, cx + hw, at, true);
      break;
    }
    case 5: {  // trema
      int16_t d = max<int16_t>(1, u);
      fillRect(cx - u - d, ab - d + 1, d, d, c);
      fillRect(cx + u, ab - d + 1, d, d, c);
      break;
    }
    case 6:  // cedilha
      drawLine(cx, bottom, cx, bottom + u, c);
      drawLine(cx, bottom + u, cx + u, bottom + u + (u + 1) / 2, c);
      drawLine(cx + u, bottom + u + (u + 1) / 2, cx - u, bottom + 2 * u + 1, c);
      break;
    case 7:  // anel
      drawCircle(cx, ab - u, u, c);
      break;
  }
}

int16_t EPD_Graphics::textWidth(const char *text) {
  int16_t best = 0, cur = 0;
  const char *p = text;
  while (*p) {
    uint16_t cp = nextCodepoint(p);
    if (cp == '\n') {
      best = max(best, cur);
      cur = 0;
    } else if (cp >= 0x20) {
      cur += charAdvance(cp);
    }
  }
  return max(best, cur);
}

void EPD_Graphics::drawTextCentered(int16_t y, const char *text) {
  // Centraliza cada linha separadamente, pela largura da tela já rotacionada.
  const char *lineStart = text;
  int16_t lineY = y;
  while (true) {
    const char *end = strchr(lineStart, '\n');
    size_t len = end ? (size_t)(end - lineStart) : strlen(lineStart);

    char stackBuf[96];
    char *line = len < sizeof(stackBuf) ? stackBuf : (char *)malloc(len + 1);
    if (!line) return;
    memcpy(line, lineStart, len);
    line[len] = '\0';

    setCursor((_width - textWidth(line)) / 2, lineY);
    print(line);
    if (line != stackBuf) free(line);

    if (!end) break;
    lineY += (gfxFont ? (int16_t)gfxFont->yAdvance : 8) * textsize_y;
    lineStart = end + 1;
  }
}

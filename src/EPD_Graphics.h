#ifndef EPD_GRAPHICS_H
#define EPD_GRAPHICS_H

// EPD_Graphics - driver para o e-Paper Waveshare 7.3" (F), 7 cores, 800x480.
// Desenho (linhas, círculos, texto, rotação...) vem da Adafruit_GFX;
// esta classe cuida do buffer de 4 bits por pixel, do UTF-8 e do painel.

#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>

// ====== CORES (4 bits por pixel) ======
#define EPD_BLACK  0x0
#define EPD_WHITE  0x1
#define EPD_GREEN  0x2
#define EPD_BLUE   0x3
#define EPD_RED    0x4
#define EPD_YELLOW 0x5
#define EPD_ORANGE 0x6

// ====== PINOS PADRÃO (podem ser trocados no construtor) ======
#ifndef EPD_PIN_SCK
#define EPD_PIN_SCK  8
#endif
#ifndef EPD_PIN_MOSI
#define EPD_PIN_MOSI 46
#endif
#ifndef EPD_PIN_CS
#define EPD_PIN_CS   17
#endif
#ifndef EPD_PIN_BUSY
#define EPD_PIN_BUSY 5
#endif
#ifndef EPD_PIN_RST
#define EPD_PIN_RST  7
#endif
#ifndef EPD_PIN_DC
#define EPD_PIN_DC   16
#endif

// Mesmo a 10 MHz o envio do frame leva ~150 ms, contra ~30 s de refresh:
// velocidade maior não ganha nada perceptível e arrisca corromper dados.
#ifndef EPD_SPI_FREQUENCY
#define EPD_SPI_FREQUENCY 20000000
#endif

// Tempo máximo esperando o pino BUSY (o refresh completo leva ~30 s).
#ifndef EPD_BUSY_TIMEOUT_MS
#define EPD_BUSY_TIMEOUT_MS 60000
#endif

// Defina EPD_DEBUG antes de incluir para ver mensagens na Serial.
#ifdef EPD_DEBUG
#define EPD_LOG(...) Serial.printf(__VA_ARGS__)
#else
#define EPD_LOG(...) do {} while (0)
#endif

class EPD_Graphics : public Adafruit_GFX {
public:
  static constexpr int16_t PANEL_WIDTH = 800;
  static constexpr int16_t PANEL_HEIGHT = 480;
  static constexpr size_t BUFFER_SIZE = (size_t)PANEL_WIDTH * PANEL_HEIGHT / 2;

  EPD_Graphics(int8_t sck = EPD_PIN_SCK, int8_t mosi = EPD_PIN_MOSI,
               int8_t cs = EPD_PIN_CS, int8_t dc = EPD_PIN_DC,
               int8_t rst = EPD_PIN_RST, int8_t busy = EPD_PIN_BUSY,
               uint32_t spiFrequency = EPD_SPI_FREQUENCY);
  ~EPD_Graphics();

  // ---- Inicialização ----
  bool begin();   // aloca o buffer (PSRAM se houver) e inicializa o painel
  void end();     // espera o refresh, põe o painel para dormir e libera o buffer

  // ---- Atualização do painel ----
  // Envia o buffer ao painel e dispara o refresh em segundo plano.
  // Quando retorna, o buffer já pode ser redesenhado. Retorna false se já
  // houver um refresh em andamento (ou se o painel não respondeu).
  bool update();
  // O mesmo que update(), sem o retorno. Mantém o nome da versão anterior e
  // sobrescreve o display() virtual que a Adafruit_GFX 2.x passou a ter
  // (sem "override" para continuar compilando com a 1.x).
  void display() { update(); }
  // Igual a update(), mas só retorna quando o refresh terminar.
  bool displayBlocking();
  // Adafruit_GFX 2.x: limpa o buffer (para branco), sem atualizar o painel.
  void clearDisplay() { fillScreen(EPD_WHITE); }
  bool isUpdating() const { return _updating; }
  // Espera o refresh em andamento terminar. false = estourou o tempo.
  bool waitForUpdate(uint32_t timeoutMs = EPD_BUSY_TIMEOUT_MS);
  // Compatibilidade com a versão anterior: o mesmo que waitForUpdate().
  void waitBusy() { waitForUpdate(); }
  // Sono profundo. O próximo display() reinicializa o painel sozinho.
  void sleepDisplay();

  // ---- Buffer ----
  void clearScreen(uint16_t color = EPD_WHITE) { fillScreen(color); } // só o buffer
  uint8_t getPixel(int16_t x, int16_t y) const;
  uint8_t *getBuffer() { return _buffer; }

  // ---- Desenho (sobrescritas da Adafruit_GFX) ----
  void drawPixel(int16_t x, int16_t y, uint16_t color) override;
  void fillScreen(uint16_t color) override;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override;
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override;

  // ---- Texto ----
  // UTF-8 é decodificado aqui. A fonte padrão (5x8) tem os acentos Latin-1.
  // Fontes GFX sem acentos (as FreeSans comuns, 0x20-0x7E) recebem o acento
  // desenhado por cima da letra base; se a fonte tiver o caractere, ele é usado.
  using Print::write;
  size_t write(uint8_t c) override;
  // '\n' volta para o x do último setCursor() (e não para x = 0).
  void setCursor(int16_t x, int16_t y);
  // Sem o deslocamento de 6 px que a Adafruit_GFX aplica ao trocar de fonte.
  void setFont(const GFXfont *f = nullptr);
  void drawText(const char *text) { print(text); }
  void drawTextCentered(int16_t y, const char *text);
  // Largura em pixels da linha mais longa do texto (UTF-8), na fonte atual.
  int16_t textWidth(const char *text);

  int16_t getWidth() { return width(); }
  int16_t getHeight() { return height(); }

private:
  SPIClass _spi;
  SPISettings _spiSettings;
  int8_t _sck, _mosi, _cs, _dc, _rst, _busy;
  uint8_t *_buffer = nullptr;
  volatile bool _updating = false;
  volatile bool _lastRefreshOk = true;
  bool _panelReady = false;   // false depois de sleepDisplay() ou de erro
  bool _hwStarted = false;
  int16_t _lineStartX = 0;

  // UTF-8
  uint8_t _utf8Remaining = 0;
  uint32_t _utf8Codepoint = 0;

  // Painel
  void hardwareReset();
  bool initPanel();
  bool waitBusyPin(uint32_t timeoutMs);
  void sendCommand(uint8_t cmd);
  void sendData(uint8_t data);
  void sendData(const uint8_t *data, size_t len);
  bool startRefresh();          // envia o buffer (rápido); o refresh segue no painel
  void finishRefresh();         // espera o refresh e desliga a alimentação do painel
  static void refreshTask(void *arg);

  // Texto
  void drawCodepoint(uint16_t cp);
  void newLine();
  int16_t charAdvance(uint16_t cp);
  void drawChar5x8(int16_t x, int16_t y, uint16_t cp);
  void drawGfxGlyph(int16_t x, int16_t y, uint8_t c, int16_t clipTopY);
  void drawAccent(int16_t x, int16_t y, uint8_t base, uint8_t accent);

  inline void setPhysicalPixel(int16_t x, int16_t y, uint8_t color);
  void fillPhysicalRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);
};

#endif // EPD_GRAPHICS_H

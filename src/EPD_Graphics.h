#ifndef EPD_GRAPHICS_H
#define EPD_GRAPHICS_H

#include <Arduino.h>
#include <SPI.h>
#include <Print.h>

// Incluir gfxfont.h da biblioteca Adafruit GFX
#include <gfxfont.h>

// ====== CONFIGURAÇÕES DO DISPLAY ======
#define EPD_WIDTH 800
#define EPD_HEIGHT 480
#define EPD_BUFFER_SIZE (EPD_WIDTH * EPD_HEIGHT / 2)

// Cores disponíveis (4 bits por pixel)
#define EPD_BLACK 0x0
#define EPD_WHITE 0x1
#define EPD_GREEN 0x2
#define EPD_BLUE 0x3
#define EPD_RED 0x4
#define EPD_YELLOW 0x5
#define EPD_ORANGE 0x6

// Pinos SPI
#define PIN_SPI_SCK 8
#define PIN_SPI_DIN 46
#define PIN_SPI_CS 17
#define PIN_SPI_BUSY 5
#define PIN_SPI_RST 7
#define PIN_SPI_DC 16
#define SPI_FREQUENCY 40000000

// ====== CLASSE PRINCIPAL ======
class EPD_Graphics: public Print {
private:
  SPIClass hspi;
  uint8_t *frameBuffer;
  bool bufferAllocated;
  int16_t cursor_x, cursor_y;
  uint8_t text_size;
  uint8_t text_color;
  uint8_t text_bgcolor;
  uint8_t rotation;
  uint8_t utf8_state;      // Estado da decodificação UTF-8
  uint16_t utf8_codepoint; // Codepoint Unicode acumulado
  uint8_t utf8ToLatin1(uint16_t codepoint);
  GFXfont *gfxFont;  // Ponteiro para fonte GFX

  // Funções de baixo nível
  void displayInternal();
  friend void displayUpdateTask(void* parameter);
  void reset();
  void sendCommand(uint8_t command);
  void sendData(uint8_t data);
  void sendDataBuffer(const uint8_t *data, size_t length);
  int initInterface();
  void getRotatedCoords(int16_t x, int16_t y, int16_t *rx, int16_t *ry);
  
  // Função auxiliar para definir pixel no buffer
  void setPixelInBuffer(int16_t x, int16_t y, uint8_t color);
  uint8_t getPixelFromBuffer(int16_t x, int16_t y);

public:
  EPD_Graphics();
  ~EPD_Graphics();
  
  // Inicialização
  bool begin();
  void end();
  
  // Controle do display
  void clearScreen(uint8_t color = EPD_WHITE);
  void display();
  void sleepDisplay();
  void setRotation(uint8_t r);
  void waitBusy();
  
  // Desenho de formas básicas
  void drawPixel(int16_t x, int16_t y, uint8_t color);
  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color);
  void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);
  void drawCircle(int16_t x0, int16_t y0, int16_t r, uint8_t color);
  void fillCircle(int16_t x0, int16_t y0, int16_t r, uint8_t color);
  void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color);
  void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color);
  
  // Controles de desenho de texto
  void setCursor(int16_t x, int16_t y);
  void setTextSize(uint8_t s);
  void setTextColor(uint8_t c);
  void setTextColor(uint8_t c, uint8_t bg);
  void setFont(const GFXfont *f = nullptr);
  virtual size_t write(uint8_t c);
  
  // Desenho de texto
  void drawChar(uint8_t c);
  void drawText(const char *text);
  void drawTextCentered(int16_t y, const char *text);
  
  // Utilitários
  void fillScreen(uint8_t color);
  int16_t getWidth() {
    return (rotation == 1 || rotation == 3) ? EPD_HEIGHT : EPD_WIDTH;
  }
  int16_t getHeight() {
    return (rotation == 1 || rotation == 3) ? EPD_WIDTH : EPD_HEIGHT;
  }
};

// ====== IMPLEMENTAÇÃO ======

EPD_Graphics::EPD_Graphics() : hspi(HSPI) {
  frameBuffer = nullptr;
  bufferAllocated = false;
  cursor_x = 0;
  cursor_y = 0;
  text_size = 1;
  text_color = EPD_BLACK;
  text_bgcolor = EPD_WHITE;
  rotation = 0;
  utf8_state = 0;
  utf8_codepoint = 0;
  gfxFont = nullptr;
}

EPD_Graphics::~EPD_Graphics() {
  end();
}

bool EPD_Graphics::begin() {
  // Alocar buffer de frame
  frameBuffer = (uint8_t * ) malloc(EPD_BUFFER_SIZE);
  if (!frameBuffer) {
    Serial.println("ERRO: Falha ao alocar memória para o buffer!");
    return false;
  }
  bufferAllocated = true;
  // Inicializar interface
  if (initInterface() != 0) {
    free(frameBuffer);
    bufferAllocated = false;
    return false;
  }
  // Limpar buffer
  fillScreen(EPD_WHITE);
  Serial.println("EPD_Graphics: Inicializado com sucesso!");
  return true;
}

void EPD_Graphics::end() {
  if (bufferAllocated && frameBuffer) {
    free(frameBuffer);
    frameBuffer = nullptr;
    bufferAllocated = false;
  }
}

void EPD_Graphics::reset() {
  Serial.println("EPD_Graphics: Reset!");
  digitalWrite(PIN_SPI_RST, HIGH);
  delay(20);
  digitalWrite(PIN_SPI_RST, LOW);
  delay(1);
  digitalWrite(PIN_SPI_RST, HIGH);
  delay(20);
}

void EPD_Graphics::sendCommand(uint8_t command) {
  digitalWrite(PIN_SPI_CS, LOW);
  digitalWrite(PIN_SPI_DC, LOW);
  hspi.transfer(command);
  digitalWrite(PIN_SPI_CS, HIGH);
}

void EPD_Graphics::sendData(uint8_t data) {
  digitalWrite(PIN_SPI_CS, LOW);
  digitalWrite(PIN_SPI_DC, HIGH);
  hspi.transfer(data);
  digitalWrite(PIN_SPI_CS, HIGH);
}

void EPD_Graphics::sendDataBuffer(const uint8_t * data, size_t length) {
  digitalWrite(PIN_SPI_CS, LOW);
  digitalWrite(PIN_SPI_DC, HIGH);
  hspi.transferBytes(data, NULL, length);
  digitalWrite(PIN_SPI_CS, HIGH);
}

void EPD_Graphics::waitBusy() {
  while (!digitalRead(PIN_SPI_BUSY)) {
    delay(1);
  }
}

void EPD_Graphics::sleepDisplay() {
  Serial.println("EPD_Graphics: Sleep!");
  sendCommand(0x07);
  sendData(0xA5);
  delay(10);
  digitalWrite(PIN_SPI_RST, LOW); // Reset
}

int EPD_Graphics::initInterface() {
  pinMode(PIN_SPI_CS, OUTPUT);
  pinMode(PIN_SPI_RST, OUTPUT);
  pinMode(PIN_SPI_DC, OUTPUT);
  pinMode(PIN_SPI_BUSY, INPUT);
  hspi.begin(PIN_SPI_SCK, -1, PIN_SPI_DIN, PIN_SPI_CS);
  hspi.beginTransaction(SPISettings(SPI_FREQUENCY, MSBFIRST, SPI_MODE0));
  reset();
  delay(20);
  waitBusy();
  // SequÊncia de inicialização do display
  sendCommand(0xAA);
  sendData(0x49);
  sendData(0x55);
  sendData(0x20);
  sendData(0x08);
  sendData(0x09);
  sendData(0x18);
  sendCommand(0x01);
  sendData(0x3F);
  sendData(0x00);
  sendData(0x32);
  sendData(0x2A);
  sendData(0x0E);
  sendData(0x2A);
  sendCommand(0x00);
  sendData(0x5F);
  sendData(0x69);
  sendCommand(0x03);
  sendData(0x00);
  sendData(0x54);
  sendData(0x00);
  sendData(0x44);
  sendCommand(0x05);
  sendData(0x40);
  sendData(0x1F);
  sendData(0x1F);
  sendData(0x2C);
  sendCommand(0x06);
  sendData(0x6F);
  sendData(0x1F);
  sendData(0x1F);
  sendData(0x22);
  sendCommand(0x08);
  sendData(0x6F);
  sendData(0x1F);
  sendData(0x1F);
  sendData(0x22);
  sendCommand(0x13);
  sendData(0x00);
  sendData(0x04);
  sendCommand(0x30);
  sendData(0x3C);
  sendCommand(0x41);
  sendData(0x00);
  sendCommand(0x50);
  sendData(0x3F);
  sendCommand(0x60);
  sendData(0x02);
  sendData(0x00);
  sendCommand(0x61);
  sendData(0x03);
  sendData(0x20);
  sendData(0x01);
  sendData(0xE0);
  sendCommand(0x82);
  sendData(0x1E);
  sendCommand(0x84);
  sendData(0x00);
  sendCommand(0x86);
  sendData(0x00);
  sendCommand(0xE3);
  sendData(0x2F);
  sendCommand(0xE0);
  sendData(0x00);
  sendCommand(0xE6);
  sendData(0x00);
  return 0;
}

// Task que executa a atualização - FORA da classe, DEPOIS da declaração
void displayUpdateTask(void* parameter) {
    EPD_Graphics* epd = (EPD_Graphics*)parameter;
    
    // Executar atualização do display
    epd->displayInternal();
    
    // Deletar a task quando terminar
    vTaskDelete(NULL);
}

// Método público que cria a task
void EPD_Graphics::display() {
    xTaskCreatePinnedToCore(
        displayUpdateTask,
        "DisplayUpdate",
        8192,  // 8KB de stack
        this,
        1,     // Prioridade
        NULL,
        1      // Core 1
    );
}

// Método PRIVADO que faz o trabalho pesado
void EPD_Graphics::displayInternal() {
    // Power ON
    Serial.println("EPD_Graphics: Ligando...");
    sendCommand(0x04);
    waitBusy();
    
    // Enviar dados do buffer
    Serial.println("EPD_Graphics: Enviando frame buffer...");
    sendCommand(0x10);
    sendDataBuffer(frameBuffer, EPD_BUFFER_SIZE);
    
    // Refresh
    Serial.println("EPD_Graphics: Atualizando tela...");
    sendCommand(0x12);
    sendData(0x00);
    waitBusy();
    
    // Power OFF
    Serial.println("EPD_Graphics: Desligando...");
    sendCommand(0x02);
    sendData(0x00);
    waitBusy();
    
    Serial.println("EPD_Graphics: Finalizado!");
}

void EPD_Graphics::getRotatedCoords(int16_t x, int16_t y, int16_t *rx, int16_t *ry) {
  switch (rotation) {
    case 0: // 0 graus (normal)
      *rx = x;
      *ry = y;
      break;
    case 1: // 90 graus (horário)
      *rx = EPD_WIDTH - 1 - y;
      *ry = x;
      break;
    case 2: // 180 graus
      *rx = EPD_WIDTH - 1 - x;
      *ry = EPD_HEIGHT - 1 - y;
      break;
    case 3: // 270 graus (anti-horário)
      *rx = y;
      *ry = EPD_HEIGHT - 1 - x;
      break;
    default:
      *rx = x;
      *ry = y;
      break;
  }
}

void EPD_Graphics::setRotation(uint8_t r) {
  rotation = r % 4; // Garante valores 0-3
}

void EPD_Graphics::setPixelInBuffer(int16_t x, int16_t y, uint8_t color) {
  if (x < 0 || x >= EPD_WIDTH || y < 0 || y >= EPD_HEIGHT) return;
  size_t index = (y * EPD_WIDTH + x) / 2;
  if (x % 2 == 0) {
    // Pixel par (high nibble)
    frameBuffer[index] = (frameBuffer[index] & 0x0F) | (color << 4);
  } else {
    // Pixel ímpar (low nibble)
    frameBuffer[index] = (frameBuffer[index] & 0xF0) | color;
  }
}

uint8_t EPD_Graphics::getPixelFromBuffer(int16_t x, int16_t y) {
  if (x < 0 || x >= EPD_WIDTH || y < 0 || y >= EPD_HEIGHT) return EPD_WHITE;
  size_t index = (y * EPD_WIDTH + x) / 2;
  if (x % 2 == 0) {
    return (frameBuffer[index] >> 4) & 0x0F;
  } else {
    return frameBuffer[index] & 0x0F;
  }
}

void EPD_Graphics::fillScreen(uint8_t color) {
  uint8_t colorByte = (color << 4) | color;
  memset(frameBuffer, colorByte, EPD_BUFFER_SIZE);
}

void EPD_Graphics::clearScreen(uint8_t color) {
  fillScreen(color);
}

void EPD_Graphics::drawPixel(int16_t x, int16_t y, uint8_t color) {
  int16_t rx, ry;
  getRotatedCoords(x, y, &rx, &ry);
  setPixelInBuffer(rx, ry, color);
}

void EPD_Graphics::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color) {
  int16_t dx = abs(x1 - x0);
  int16_t dy = abs(y1 - y0);
  int16_t sx = (x0 < x1) ? 1 : -1;
  int16_t sy = (y0 < y1) ? 1 : -1;
  int16_t err = dx - dy;
  while (true) {
    drawPixel(x0, y0, color);
    if (x0 == x1 && y0 == y1) break;
    int16_t e2 = 2 * err;
    if (e2 > -dy) {
      err -= dy;
      x0 += sx;
    }
    if (e2 < dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void EPD_Graphics::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color) {
  drawLine(x, y, x + w - 1, y, color);
  drawLine(x + w - 1, y, x + w - 1, y + h - 1, color);
  drawLine(x + w - 1, y + h - 1, x, y + h - 1, color);
  drawLine(x, y + h - 1, x, y, color);
}

void EPD_Graphics::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color) {
  for (int16_t i = x; i < x + w; i++) {
    for (int16_t j = y; j < y + h; j++) {
      drawPixel(i, j, color);
    }
  }
}

void EPD_Graphics::drawCircle(int16_t x0, int16_t y0, int16_t r, uint8_t color) {
  int16_t x = r;
  int16_t y = 0;
  int16_t err = 0;
  while (x >= y) {
    drawPixel(x0 + x, y0 + y, color);
    drawPixel(x0 + y, y0 + x, color);
    drawPixel(x0 - y, y0 + x, color);
    drawPixel(x0 - x, y0 + y, color);
    drawPixel(x0 - x, y0 - y, color);
    drawPixel(x0 - y, y0 - x, color);
    drawPixel(x0 + y, y0 - x, color);
    drawPixel(x0 + x, y0 - y, color);
    if (err <= 0) {
      y += 1;
      err += 2 * y + 1;
    }
    if (err > 0) {
      x -= 1;
      err -= 2 * x + 1;
    }
  }
}

void EPD_Graphics::fillCircle(int16_t x0, int16_t y0, int16_t r, uint8_t color) {
  for (int16_t y = -r; y <= r; y++) {
    for (int16_t x = -r; x <= r; x++) {
      if (x * x + y * y <= r * r) {
        drawPixel(x0 + x, y0 + y, color);
      }
    }
  }
}

void EPD_Graphics::drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color) {
  drawLine(x0, y0, x1, y1, color);
  drawLine(x1, y1, x2, y2, color);
  drawLine(x2, y2, x0, y0, color);
}

void EPD_Graphics::fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t color) {
  // Ordenar vértices por y
  if (y0 > y1) {
    int16_t t = y0;
    y0 = y1;
    y1 = t;
    t = x0;
    x0 = x1;
    x1 = t;
  }
  if (y1 > y2) {
    int16_t t = y1;
    y1 = y2;
    y2 = t;
    t = x1;
    x1 = x2;
    x2 = t;
  }
  if (y0 > y1) {
    int16_t t = y0;
    y0 = y1;
    y1 = t;
    t = x0;
    x0 = x1;
    x1 = t;
  }
  if (y1 == y2) {
    // Triângulo de base inferior
    for (int16_t y = y0; y <= y1; y++) {
      int16_t xa = x0 + (x1 - x0) * (y - y0) / (y1 - y0);
      int16_t xb = x0 + (x2 - x0) * (y - y0) / (y2 - y0);
      if (xa > xb) {
        int16_t t = xa;
        xa = xb;
        xb = t;
      }
      drawLine(xa, y, xb, y, color);
    }
  } else if (y0 == y1) {
    // Triângulo de base superior
    for (int16_t y = y0; y <= y2; y++) {
      int16_t xa = x0 + (x2 - x0) * (y - y0) / (y2 - y0);
      int16_t xb = x1 + (x2 - x1) * (y - y1) / (y2 - y1);
      if (xa > xb) {
        int16_t t = xa;
        xa = xb;
        xb = t;
      }
      drawLine(xa, y, xb, y, color);
    }
  } else {
    // Triângulo geral
    for (int16_t y = y0; y <= y2; y++) {
      int16_t xa = x0 + (x2 - x0) * (y - y0) / (y2 - y0);
      int16_t xb;
      if (y < y1) {
        xb = x0 + (x1 - x0) * (y - y0) / (y1 - y0);
      } else {
        xb = x1 + (x2 - x1) * (y - y1) / (y2 - y1);
      }
      if (xa > xb) {
        int16_t t = xa;
        xa = xb;
        xb = t;
      }
      drawLine(xa, y, xb, y, color);
    }
  }
}

// Font 5x7 básica (bitmap) - dados organizados em colunas
const uint8_t font5x7[][5] = {
  {0x00, 0x00, 0x00, 0x00, 0x00}, // (espaço) 32
  {0x00, 0x00, 0x5F, 0x00, 0x00}, // ! 33
  {0x00, 0x07, 0x00, 0x07, 0x00}, // " 34
  {0x14, 0x7F, 0x14, 0x7F, 0x14}, // # 35
  {0x24, 0x2A, 0x7F, 0x2A, 0x12}, // $ 36
  {0x23, 0x13, 0x08, 0x64, 0x62}, // % 37
  {0x36, 0x49, 0x55, 0x22, 0x50}, // & 38
  {0x00, 0x05, 0x03, 0x00, 0x00}, // ' 39
  {0x00, 0x1C, 0x22, 0x41, 0x00}, // ( 40
  {0x00, 0x41, 0x22, 0x1C, 0x00}, // ) 41
  {0x08, 0x2A, 0x1C, 0x2A, 0x08}, // * 42
  {0x08, 0x08, 0x3E, 0x08, 0x08}, // + 43
  {0x00, 0x50, 0x30, 0x00, 0x00}, // , 44
  {0x08, 0x08, 0x08, 0x08, 0x08}, // - 45
  {0x00, 0x60, 0x60, 0x00, 0x00}, // . 46
  {0x20, 0x10, 0x08, 0x04, 0x02}, // / 47
  {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0 48
  {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1 49
  {0x42, 0x61, 0x51, 0x49, 0x46}, // 2 50
  {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3 51
  {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4 52
  {0x27, 0x45, 0x45, 0x45, 0x39}, // 5 53
  {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6 54
  {0x01, 0x71, 0x09, 0x05, 0x03}, // 7 55
  {0x36, 0x49, 0x49, 0x49, 0x36}, // 8 56
  {0x06, 0x49, 0x49, 0x29, 0x1E}, // 9 57
  {0x00, 0x36, 0x36, 0x00, 0x00}, // : 58
  {0x00, 0x56, 0x36, 0x00, 0x00}, // ; 59
  {0x00, 0x08, 0x14, 0x22, 0x41}, // < 60
  {0x14, 0x14, 0x14, 0x14, 0x14}, // = 61
  {0x41, 0x22, 0x14, 0x08, 0x00}, // > 62
  {0x02, 0x01, 0x51, 0x09, 0x06}, // ? 63
  {0x32, 0x49, 0x79, 0x41, 0x3E}, // @ 64
  {0x7E, 0x11, 0x11, 0x11, 0x7E}, // A 65
  {0x7F, 0x49, 0x49, 0x49, 0x36}, // B 66
  {0x3E, 0x41, 0x41, 0x41, 0x22}, // C 67
  {0x7F, 0x41, 0x41, 0x22, 0x1C}, // D 68
  {0x7F, 0x49, 0x49, 0x49, 0x41}, // E 69
  {0x7F, 0x09, 0x09, 0x01, 0x01}, // F 70
  {0x3E, 0x41, 0x41, 0x51, 0x32}, // G 71
  {0x7F, 0x08, 0x08, 0x08, 0x7F}, // H 72
  {0x00, 0x41, 0x7F, 0x41, 0x00}, // I 73
  {0x20, 0x40, 0x41, 0x3F, 0x01}, // J 74
  {0x7F, 0x08, 0x14, 0x22, 0x41}, // K 75
  {0x7F, 0x40, 0x40, 0x40, 0x40}, // L 76
  {0x7F, 0x02, 0x04, 0x02, 0x7F}, // M 77
  {0x7F, 0x04, 0x08, 0x10, 0x7F}, // N 78
  {0x3E, 0x41, 0x41, 0x41, 0x3E}, // O 79
  {0x7F, 0x09, 0x09, 0x09, 0x06}, // P 80
  {0x3E, 0x41, 0x51, 0x21, 0x5E}, // Q 81
  {0x7F, 0x09, 0x19, 0x29, 0x46}, // R 82
  {0x46, 0x49, 0x49, 0x49, 0x31}, // S 83
  {0x01, 0x01, 0x7F, 0x01, 0x01}, // T 84
  {0x3F, 0x40, 0x40, 0x40, 0x3F}, // U 85
  {0x1F, 0x20, 0x40, 0x20, 0x1F}, // V 86
  {0x7F, 0x20, 0x18, 0x20, 0x7F}, // W 87
  {0x63, 0x14, 0x08, 0x14, 0x63}, // X 88
  {0x03, 0x04, 0x78, 0x04, 0x03}, // Y 89
  {0x61, 0x51, 0x49, 0x45, 0x43}, // Z 90
  {0x00, 0x00, 0x00, 0x00, 0x00}, // [ 91
  {0x00, 0x00, 0x00, 0x00, 0x00}, // \ 92
  {0x00, 0x00, 0x00, 0x00, 0x00}, // ] 93
  {0x00, 0x00, 0x00, 0x00, 0x00}, // ^ 94
  {0x00, 0x00, 0x00, 0x00, 0x00}, // _ 95
  {0x00, 0x00, 0x00, 0x00, 0x00}, // ` 96
  {0x20, 0x54, 0x54, 0x54, 0x78}, // a 97
  {0x7F, 0x48, 0x44, 0x44, 0x38}, // b 98
  {0x38, 0x44, 0x44, 0x44, 0x20}, // c 99
  {0x38, 0x44, 0x44, 0x48, 0x7F}, // d 100
  {0x38, 0x54, 0x54, 0x54, 0x18}, // e 101
  {0x08, 0x7E, 0x09, 0x01, 0x02}, // f 102
  {0x0C, 0x52, 0x52, 0x52, 0x3E}, // g 103
  {0x7F, 0x08, 0x04, 0x04, 0x78}, // h 104
  {0x00, 0x44, 0x7D, 0x40, 0x00}, // i 105
  {0x20, 0x40, 0x44, 0x3D, 0x00}, // j 106
  {0x7F, 0x10, 0x28, 0x44, 0x00}, // k 107
  {0x00, 0x41, 0x7F, 0x40, 0x00}, // l 108
  {0x7C, 0x04, 0x18, 0x04, 0x78}, // m 109
  {0x7C, 0x08, 0x04, 0x04, 0x78}, // n 110
  {0x38, 0x44, 0x44, 0x44, 0x38}, // o 111
  {0x7C, 0x14, 0x14, 0x14, 0x08}, // p 112
  {0x08, 0x14, 0x14, 0x18, 0x7C}, // q 113
  {0x7C, 0x08, 0x04, 0x04, 0x08}, // r 114
  {0x48, 0x54, 0x54, 0x54, 0x20}, // s 115
  {0x04, 0x3F, 0x44, 0x40, 0x20}, // t 116
  {0x3C, 0x40, 0x40, 0x20, 0x7C}, // u 117
  {0x1C, 0x20, 0x40, 0x20, 0x1C}, // v 118
  {0x3C, 0x40, 0x30, 0x40, 0x3C}, // w 119
  {0x44, 0x28, 0x10, 0x28, 0x44}, // x 120
  {0x0C, 0x50, 0x50, 0x50, 0x3C}, // y 121
  {0x44, 0x64, 0x54, 0x4C, 0x44}, // z 122
      // 128 - Ç (cedilha)  (corpo = 'C', bit7 na col2 = haste do cedilha)
    {0x3E, 0x41, 0xC1, 0x41, 0x22},
    
    // 129 - ü
    {0x3C, 0x40, 0x42, 0x20, 0x7C},
    
    // 130 - é
    {0x38, 0x55, 0x56, 0x54, 0x18},
    
    // 131 - â
    {0x20, 0x55, 0x54, 0x55, 0x78},
    
    // 132 - ä
    {0x20, 0x55, 0x54, 0x55, 0x78},
    
    // 133 - à
    {0x20, 0x54, 0x55, 0x56, 0x78},
    
    // 134 - å (não usado no português)
    {0x20, 0x54, 0x55, 0x54, 0x79},
    
    // 135 - ç  (corpo = 'c', bit7 nos cols 1+2 = gancho do cedilha)
    {0x38, 0xC4, 0xC4, 0x44, 0x20},
    
    // 136 - ê
    {0x38, 0x55, 0x54, 0x55, 0x18},
    
    // 137 - ë (não usado no português)
    {0x38, 0x55, 0x54, 0x55, 0x18},
    
    // 138 - è
    {0x38, 0x54, 0x55, 0x56, 0x18},
    
    // 139 - ï
    {0x00, 0x45, 0x7C, 0x45, 0x00},
    
    // 140 - î
    {0x00, 0x44, 0x7D, 0x46, 0x00},
    
    // 141 - ì
    {0x00, 0x42, 0x7D, 0x44, 0x00},
    
    // 142 - Ä (maiúsculo)
    {0x7C, 0x15, 0x12, 0x15, 0x7C},
    
    // 143 - Å
    {0x7C, 0x15, 0x12, 0x15, 0x7C},
    
    // === ACENTOS COMUNS NO PORTUGUÊS ===
    // 144 - É
    {0x7C, 0x55, 0x56, 0x54, 0x44},
    
    // 145 - Ê  
    {0x7C, 0x55, 0x54, 0x55, 0x44},
    
    // 146 - Á
    {0x7C, 0x15, 0x12, 0x15, 0x7C},
    
    // 147 - Â
    {0x7C, 0x15, 0x12, 0x15, 0x7C},
    
    // 148 - À
    {0x7C, 0x14, 0x13, 0x16, 0x7C},
    
    // 149 - Ã
    {0x7C, 0x15, 0x12, 0x15, 0x7C},
    
    // 150 - ã
    {0x20, 0x55, 0x52, 0x55, 0x78},
    
    // 151 - Õ
    {0x38, 0x45, 0x42, 0x45, 0x38},
    
    // 152 - õ
    {0x38, 0x45, 0x42, 0x45, 0x38},
    
    // 153 - Ó
    {0x38, 0x45, 0x46, 0x44, 0x38},
    
    // 154 - ó
    {0x38, 0x45, 0x46, 0x44, 0x38},
    
    // 155 - Ô
    {0x38, 0x45, 0x44, 0x45, 0x38},
    
    // 156 - ô
    {0x38, 0x45, 0x44, 0x45, 0x38},
    
    // 157 - Í
    {0x00, 0x45, 0x7E, 0x45, 0x00},
    
    // 158 - í
    {0x00, 0x45, 0x7C, 0x45, 0x00},
    
    // 159 - Ú
    {0x3C, 0x41, 0x42, 0x40, 0x3C},
    
    // 160 - ú
    {0x3C, 0x41, 0x42, 0x20, 0x7C},
};

void EPD_Graphics::setCursor(int16_t x, int16_t y) {
  cursor_x = x;
  cursor_y = y;
}

void EPD_Graphics::setTextSize(uint8_t s) {
  if (s > 0) {
    text_size = s;
  }
}

void EPD_Graphics::setFont(const GFXfont *f) {
    gfxFont = (GFXfont *)f;
}

void EPD_Graphics::setTextColor(uint8_t c) {
  text_color = c;
  text_bgcolor = EPD_WHITE; // Define o fundo para branco (transparente na prÃ¡tica se for EPD_WHITE)
}

void EPD_Graphics::setTextColor(uint8_t c, uint8_t bg) {
  text_color = c;
  text_bgcolor = bg;
}

void EPD_Graphics::drawChar(uint8_t c) {
    if (gfxFont) {
        // Renderizar usando fonte GFX customizada
        if (c < gfxFont->first || c > gfxFont->last) {
            return; // Caractere não disponível
        }
        
        uint8_t charIndex = c - gfxFont->first;
        GFXglyph *glyph = &gfxFont->glyph[charIndex];
        uint8_t *bitmap = gfxFont->bitmap;
        
        uint16_t bitmapOffset = glyph->bitmapOffset;
        uint8_t w = glyph->width;
        uint8_t h = glyph->height;
        int8_t xo = glyph->xOffset;
        int8_t yo = glyph->yOffset;
        uint8_t bits = 0, bit = 0;
        
        for (uint8_t yy = 0; yy < h; yy++) {
            for (uint8_t xx = 0; xx < w; xx++) {
                if (!(bit++ & 7)) {
                    bits = bitmap[bitmapOffset++];
                }
                if (bits & 0x80) {
                    int16_t px = cursor_x + xo + xx;
                    int16_t py = cursor_y + yo + yy;
                    if (text_size == 1) {
                        drawPixel(px, py, text_color);
                    } else {
                        fillRect(px * text_size, py * text_size, text_size, text_size, text_color);
                    }
                }
                bits <<= 1;
            }
        }
    } else {
        // Renderizar usando fonte bitmap 5x7 + extensões
        if ((c >= 32 && c <= 122) || (c >= 128 && c <= 160)) {  // Suporta ASCII + acentos
            uint8_t charIndex;
            
            if (c >= 32 && c <= 122) {
                charIndex = c - 32;
            } else {
                charIndex = (c - 128) + 91;  // Offset após os 91 caracteres básicos (122-32+1)
            }
            
            uint8_t color = text_color;
            uint8_t bg = text_bgcolor;
            uint8_t size = text_size;
            
            for (uint8_t i = 0; i < 5; i++) {
                uint8_t line = font5x7[charIndex][i];
                for (uint8_t j = 0; j < 8; j++) {
                    int16_t pixel_x = cursor_x + (i * size);
                    int16_t pixel_y = cursor_y + (j * size);
                    if (line & (1 << j)) {
                        if (size == 1) drawPixel(pixel_x, pixel_y, color);
                        else fillRect(pixel_x, pixel_y, size, size, color);
                    } else {
                        if (bg != color) {
                            if (size == 1) drawPixel(pixel_x, pixel_y, bg);
                            else fillRect(pixel_x, pixel_y, size, size, bg);
                        }
                    }
                }
            }
        }
    }
}

void EPD_Graphics::drawText(const char * text) {
  // Desenha a partir da posição atual do cursor e a atualiza
  int16_t initial_x = cursor_x; // Salva o X inicial para quebra de linha
  while ( * text) {
    if ( * text == '\n') {
      cursor_x = initial_x; // Retorna ao X inicial
      cursor_y += 8 * text_size; // Move para a próxima linha (altura do caractere Ã© 8)
    } else {
      drawChar((uint8_t)*text); // Desenha o caractere na posição atual do cursor
      cursor_x += 6 * text_size; // Avançaa o cursor (largura do caractere Ã© 6)
    }
    text++;
  }
}

void EPD_Graphics::drawTextCentered(int16_t y,
  const char * text) {
  int16_t textWidth = strlen(text) * 6 * text_size;
  int16_t x = (EPD_WIDTH - textWidth) / 2;
  // Define o cursor na posição centralizada e desenha
  setCursor(x, y);
  drawText(text); // drawText cuidará da renderização e atualização do cursor
}

// Converte Unicode (Latin-1 Supplement) para índice da fonte
uint8_t EPD_Graphics::utf8ToLatin1(uint16_t codepoint) {
    // Mapeamento de caracteres Portuguese UTF-8 para índices da fonte
    switch(codepoint) {
        case 0x00E7: return 135; // ç minúsculo
        case 0x00C7: return 128; // Ç maiúsculo
        case 0x00E3: return 150; // ã minúsculo  
        case 0x00C3: return 149; // Ã maiúsculo
        case 0x00E1: return 131; // á
        case 0x00C1: return 146; // Á
        case 0x00E9: return 130; // é
        case 0x00C9: return 144; // É
        case 0x00EA: return 136; // ê
        case 0x00CA: return 145; // Ê
        case 0x00ED: return 158; // í
        case 0x00CD: return 157; // Í
        case 0x00F3: return 154; // ó
        case 0x00D3: return 153; // Ó
        case 0x00F4: return 156; // ô
        case 0x00D4: return 155; // Ô
        case 0x00F5: return 152; // õ
        case 0x00D5: return 151; // Õ
        case 0x00FA: return 160; // ú
        case 0x00DA: return 159; // Ú
        case 0x00E0: return 133; // à
        case 0x00C0: return 148; // À
        default: return 0; // Caractere não suportado
    }
}

size_t EPD_Graphics::write(uint8_t c) {
    // Decodificação UTF-8
    if (utf8_state == 0) {
        if (c < 0x80) {
            // ASCII puro (1 byte)
            if (c == '\n') {
                cursor_x = 0;
                cursor_y += gfxFont ? gfxFont->yAdvance * text_size : (8 * text_size);
            } else if (c != '\r') {
                drawChar(c);
                if (gfxFont) {
                    uint8_t charIndex = c - gfxFont->first;
                    if (c >= gfxFont->first && c <= gfxFont->last) {
                        cursor_x += gfxFont->glyph[charIndex].xAdvance * text_size;
                    }
                } else {
                    cursor_x += 6 * text_size;
                }
            }
        } else if ((c & 0xE0) == 0xC0) {
            // Início de sequência UTF-8 de 2 bytes
            utf8_state = 1;
            utf8_codepoint = (c & 0x1F) << 6;
        } else if ((c & 0xF0) == 0xE0) {
            // Início de sequência UTF-8 de 3 bytes
            utf8_state = 2;
            utf8_codepoint = (c & 0x0F) << 12;
        }
    } else if (utf8_state == 1) {
        // Segundo byte de UTF-8 (2 bytes)
        utf8_codepoint |= (c & 0x3F);
        uint8_t mapped = utf8ToLatin1(utf8_codepoint);
        if (mapped > 0) {
            drawChar(mapped);
            cursor_x += 6 * text_size;
        }
        utf8_state = 0;
        utf8_codepoint = 0;
    } else if (utf8_state == 2) {
        // Segundo byte de UTF-8 (3 bytes)
        utf8_codepoint |= (c & 0x3F) << 6;
        utf8_state = 3;
    } else if (utf8_state == 3) {
        // Terceiro byte de UTF-8
        utf8_codepoint |= (c & 0x3F);
        uint8_t mapped = utf8ToLatin1(utf8_codepoint);
        if (mapped > 0) {
            drawChar(mapped);
            cursor_x += 6 * text_size;
        }
        utf8_state = 0;
        utf8_codepoint = 0;
    }
    
    return 1;
}

#endif // EPD_GRAPHICS_H

#include <EPD_Graphics.h>
#include <Fonts/FreeSans12pt7b.h>

EPD_Graphics display;  // pinos padrão; ou EPD_Graphics display(sck, mosi, cs, dc, rst, busy);

void setup() {
  Serial.begin(115200);

  if (!display.begin()) {
    Serial.println("Falha ao inicializar o display");
    while (true) delay(100);
  }

  display.clearScreen(EPD_WHITE);

  // Fonte padrão 5x8, com acentos
  display.setTextSize(2);
  display.setTextColor(EPD_BLACK);
  display.setCursor(10, 10);
  display.print("Fonte padrão: ação, coração, você, à toa");

  // Fonte GFX: os acentos são desenhados sobre a letra base
  display.setFont(&FreeSans12pt7b);
  display.setTextSize(1);
  display.setTextColor(EPD_BLUE);
  display.setCursor(10, 80);
  display.print("FreeSans: MARÇO, Paixão, Proclamação, Ônibus");

  display.setTextColor(EPD_RED);
  display.drawTextCentered(140, "Texto centralizado\nem duas linhas");

  display.fillRect(10, 200, 200, 60, EPD_YELLOW);
  display.fillCircle(320, 230, 30, EPD_GREEN);
  display.drawRect(380, 200, 120, 60, EPD_ORANGE);

  display.update();         // retorna logo; o refresh (~30 s) segue em segundo plano
  display.waitForUpdate();  // opcional: espera terminar
  display.sleepDisplay();   // o próximo display() acorda o painel sozinho
}

void loop() {}

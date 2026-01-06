#include "EPD_Graphics.h"

EPD_Graphics display;

void setup() {
  Serial.begin(115200);
  
  if (!display.begin()) {
    Serial.println("Falha ao inicializar display");
    while(1);
  }
  
  display.clearScreen(EPD_WHITE);
  
  // Fonte padrão
  display.setFont();
  display.setTextSize(2);
  display.setCursor(10, 10);
  display.setTextColor(EPD_BLACK);
  display.print("Fonte padrao 5x7");
  
  display.display();
}

void loop() {}

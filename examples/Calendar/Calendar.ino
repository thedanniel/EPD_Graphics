#include "EPD_Graphics.h"
#include <NTPClient.h>
#include <WiFi.h>
#include <WiFiUdp.h>

EPD_Graphics display;

#define BISSEXTO(Y) ((Y > 0) && !(Y % 4) && ((Y % 100) || !(Y % 400)))

const char *ssid = "ssid";
const char *password = "password";

WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "a.st1.ntp.br", -10800, 60000);

char *Meses[12] = { "JANEIRO", "FEVEREIRO", "MARÇO", "ABRIL", "MAIO", "JUNHO", "JULHO", "AGOSTO", "SETEMBRO", "OUTUBRO", "NOVEMBRO", "DEZEMBRO" };
int diasmeses[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

void setup() {
  Serial.begin(115200);

  if (!display.begin()) {
    Serial.println("Erro ao inicializar display!");
    while (1)
      ;
  }

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.print("Conectado");
  timeClient.begin();
  timeClient.update();

  display.clearScreen(EPD_WHITE);
  display.setRotation(3);
  calendario();

  display.display();
}

void loop(){};

void calendario() {
  if (BISSEXTO(timeClient.Ano())) {
    diasmeses[1] = 29;
  } else {
    diasmeses[1] = 28;
  }
  int x, y;
  x = 22;
  y = 140;
  display.setTextSize(2);
  display.setTextColor(EPD_BLACK);
  display.setCursor(30, 40);
  display.print(Meses[timeClient.Mes() - 1]);
  display.setCursor(360, 40);
  display.print(timeClient.Ano());
  display.setCursor(45, 90);
  display.setTextColor(EPD_BLACK);
  display.print("D");
  display.setTextColor(EPD_BLACK);
  display.setCursor(105, 90);
  display.print("S");
  display.setCursor(165, 90);
  display.print("T");
  display.setCursor(225, 90);
  display.print("Q");
  display.setCursor(288, 90);
  display.print("Q");
  display.setCursor(350, 90);
  display.print("S");
  display.setCursor(410, 90);
  display.print("S");
  for (int j = 0; j < diasmeses[timeClient.Mes() - 1]; j++) {
    display.setCursor((diaDaSemana(j + 1, timeClient.Mes(), timeClient.Ano()) * 62) + 28, y);
    if (j + 1 == timeClient.Dia()) {
      display.drawRect((diaDaSemana(j + 1, timeClient.Mes(), timeClient.Ano()) * 62) + 9, y - 12, 60, 40, EPD_RED);
      display.drawRect((diaDaSemana(j + 1, timeClient.Mes(), timeClient.Ano()) * 62) + 10, y - 13, 60, 40, EPD_RED);
    }
    if ((diaDaSemana(j + 1, timeClient.Mes(), timeClient.Ano()) == 0) ||  // 1. Domingo (Dia da semana 0)
        // 2. Feriados (Dia do Mês sendo iterado e Mês Atual)
        (j + 1 == 1 && timeClient.Mes() == 1) ||    // 01/JAN
        (j + 1 == 21 && timeClient.Mes() == 4) ||   // 21/ABR
        (j + 1 == 1 && timeClient.Mes() == 5) ||    // 01/MAI
        (j + 1 == 7 && timeClient.Mes() == 9) ||    // 07/SET
        (j + 1 == 12 && timeClient.Mes() == 10) ||  // 12/OUT
        (j + 1 == 2 && timeClient.Mes() == 11) ||   // 02/NOV
        (j + 1 == 15 && timeClient.Mes() == 11) ||  // 15/NOV
        (j + 1 == 20 && timeClient.Mes() == 11) ||  // 20/NOV
        (j + 1 == 25 && timeClient.Mes() == 12)     // 25/DEZ (Natal)
    ) {
      display.setTextColor(EPD_RED);
      imprimeNumero(j + 1);
    } else if (diaDaSemana(j + 1, timeClient.Mes(), timeClient.Ano()) == 6) {
      imprimeNumero(j + 1);
      y += 50;
    } else {
      display.setTextColor(EPD_BLACK);
      imprimeNumero(j + 1);
    }
  }
  display.setTextSize(1);
  display.setTextColor(EPD_RED);
  display.setCursor(30, 440);
  feriado(timeClient.Mes());
}

void imprimeNumero(int numero) {
  if (numero < 10)
    display.print('0');   // OK: Envia o caractere '0'
  display.print(numero);  // ERRO: Envia o valor inteiro (ex: 1, 15, 30) como código ASCII
}

int diaDaSemana(uint8_t dia, uint8_t mes, uint16_t ano) {
  uint16_t meses[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365 };

  uint32_t dias = ano * 365;  // days until year
  for (uint16_t i = 4; i < ano; i += 4) {
    if (BISSEXTO(i)) dias++;  // adjust leap years
  }

  dias += meses[mes - 1] + dia;
  if ((mes > 2) && BISSEXTO(ano)) dias++;
  return ((dias + 6) % 7);
}

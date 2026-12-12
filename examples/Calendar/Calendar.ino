// Calendário do mês com feriados nacionais.
// Conecta no WiFi, pega a hora por NTP, desenha o mês, atualiza o painel e
// coloca o painel para dormir. Depois redesenha sozinho quando o dia muda.

#include <WiFi.h>
#include <time.h>
#include <EPD_Graphics.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include "feriados.h"

const char *WIFI_SSID = "SEU_WIFI";
const char *WIFI_SENHA = "SUA_SENHA";

#define FUSO_HORARIO "<-03>3"  // Brasília, sem horário de verão
#define NTP_SERVIDOR "a.st1.ntp.br"

EPD_Graphics display;

static const char *const MESES[] = {
  "JANEIRO", "FEVEREIRO", "MARÇO", "ABRIL", "MAIO", "JUNHO",
  "JULHO", "AGOSTO", "SETEMBRO", "OUTUBRO", "NOVEMBRO", "DEZEMBRO"
};

int diaDesenhado = 0;

void desenharCalendario(const struct tm &agora) {
  const int dia = agora.tm_mday;
  const int mes = agora.tm_mon + 1;
  const int ano = agora.tm_year + 1900;
  const int primeiroDiaSemana = (agora.tm_wday - (dia - 1) % 7 + 7) % 7;

  Feriado feriados[MAX_FERIADOS_MES];
  int totalFeriados = feriadosDoMes(mes, ano, feriados);
  bool ehFeriado[32] = {};
  for (int i = 0; i < totalFeriados; i++) ehFeriado[feriados[i].dia] = true;

  display.setRotation(3);  // retrato: 480 x 800
  display.clearScreen(EPD_WHITE);

  // Cabeçalho
  display.setFont(&FreeSansBold12pt7b);
  display.fillRect(20, 20, 440, 34, EPD_RED);
  display.setTextColor(EPD_WHITE);
  display.setCursor(36, 45);
  display.print(MESES[mes - 1]);  // UTF-8: o "Ç" de MARÇO é desenhado pela biblioteca
  display.setCursor(386, 45);
  display.print(ano);

  // Dias da semana
  static const char INICIAIS[] = "DSTQQSS";
  for (int i = 0; i < 7; i++) {
    display.setTextColor(i == 0 ? EPD_RED : EPD_BLACK);
    display.setCursor(i * 62 + 45, 89);
    display.print(INICIAIS[i]);
  }

  // Dias do mês: domingos e feriados em vermelho, hoje destacado
  int y = 129;
  for (int d = 1; d <= diasNoMes(mes, ano); d++) {
    int diaSemana = (primeiroDiaSemana + d - 1) % 7;
    if (d == dia) {
      display.fillRect(diaSemana * 62 + 32, y - 26, 42, 36, EPD_RED);
      display.setTextColor(EPD_WHITE);
    } else {
      display.setTextColor((diaSemana == 0 || ehFeriado[d]) ? EPD_RED : EPD_BLACK);
    }
    display.setCursor(diaSemana * 62 + 40, y);
    if (d < 10) display.print('0');
    display.print(d);
    if (diaSemana == 6) y += 45;
  }

  // Legenda dos feriados na fonte padrão 5x8 (tem acentos)
  display.setFont();
  display.setTextSize(2);
  display.setTextColor(EPD_RED);
  int yLegenda = 420;
  for (int i = 0; i < totalFeriados; i++) {
    display.setCursor(32, yLegenda);
    display.printf("%u - %s", feriados[i].dia, feriados[i].nome);
    yLegenda += 20;
  }
  display.setTextSize(1);

  display.update();          // envia o buffer; o refresh (~30 s) segue em segundo plano
  display.waitForUpdate();
  display.sleepDisplay();    // o próximo update() acorda o painel sozinho
  diaDesenhado = dia;
}

void setup() {
  Serial.begin(115200);

  if (!display.begin()) {
    Serial.println("Erro ao inicializar o display");
    while (true) delay(100);
  }

  WiFi.begin(WIFI_SSID, WIFI_SENHA);
  Serial.print("Conectando");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(" conectado");

  configTzTime(FUSO_HORARIO, NTP_SERVIDOR, "pool.ntp.org");
}

void loop() {
  struct tm agora;
  if (getLocalTime(&agora, 1000) && agora.tm_mday != diaDesenhado) {
    desenharCalendario(agora);
  }
  delay(10000);
}

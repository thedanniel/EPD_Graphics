#include "feriados.h"

struct FeriadoFixo {
  uint8_t dia, mes;
  const char *nome;
};

static const FeriadoFixo FIXOS[] = {
  { 1, 1, "Confraternização Universal" },
  { 21, 4, "Tiradentes" },
  { 1, 5, "Dia do Trabalhador" },
  { 7, 9, "Independência do Brasil" },
  { 12, 10, "Nossa Sra Aparecida" },
  { 2, 11, "Dia de Finados" },
  { 15, 11, "Proclamação da República" },
  { 20, 11, "Dia Nacional de Zumbi e da Consciência Negra" },
  { 25, 12, "Natal" },
};

// Datas móveis: dias de distância da Páscoa
struct FeriadoMovel {
  int16_t deslocamento;
  const char *nome;
};

static const FeriadoMovel MOVEIS[] = {
  { -48, "Carnaval" },  // segunda
  { -47, "Carnaval" },  // terça
  { -46, "Quarta-feira de Cinzas" },
  { -2, "Paixão de Cristo" },
  { 0, "Páscoa" },
  { 60, "Corpus Christi" },
};

bool anoBissexto(int ano) {
  return (ano % 4 == 0 && ano % 100 != 0) || ano % 400 == 0;
}

int diasNoMes(int mes, int ano) {
  static const uint8_t DIAS[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  return (mes == 2 && anoBissexto(ano)) ? 29 : DIAS[mes - 1];
}

static int diaDoAno(int dia, int mes, int ano) {
  int total = dia;
  for (int m = 1; m < mes; m++) total += diasNoMes(m, ano);
  return total;
}

// Páscoa pelo algoritmo de Meeus/Jones/Butcher (só inteiros)
static int diaDoAnoPascoa(int ano) {
  int a = ano % 19, b = ano / 100, c = ano % 100;
  int d = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
  int h = (19 * a + b - d - g + 15) % 30;
  int i = c / 4, k = c % 4;
  int l = (32 + 2 * e + 2 * i - h - k) % 7;
  int m = (a + 11 * h + 22 * l) / 451;
  int mes = (h + l - 7 * m + 114) / 31;
  int dia = ((h + l - 7 * m + 114) % 31) + 1;
  return diaDoAno(dia, mes, ano);
}

int feriadosDoMes(int mes, int ano, Feriado saida[MAX_FERIADOS_MES]) {
  int n = 0;
  for (const FeriadoFixo &f : FIXOS) {
    if (f.mes == mes && n < MAX_FERIADOS_MES) saida[n++] = { f.dia, f.nome };
  }

  // Trabalhar com dia do ano evita erros quando a data cruza o fim do mês
  // (ex.: Páscoa em 1º de abril põe a Paixão de Cristo em 30 de março).
  int pascoa = diaDoAnoPascoa(ano);
  int inicioMes = diaDoAno(1, mes, ano);
  int fimMes = inicioMes + diasNoMes(mes, ano) - 1;
  for (const FeriadoMovel &f : MOVEIS) {
    int doy = pascoa + f.deslocamento;
    if (doy >= inicioMes && doy <= fimMes && n < MAX_FERIADOS_MES) {
      saida[n++] = { (uint8_t)(doy - inicioMes + 1), f.nome };
    }
  }

  // Ordena por dia (lista pequena: inserção)
  for (int i = 1; i < n; i++) {
    Feriado atual = saida[i];
    int j = i - 1;
    while (j >= 0 && saida[j].dia > atual.dia) {
      saida[j + 1] = saida[j];
      j--;
    }
    saida[j + 1] = atual;
  }
  return n;
}

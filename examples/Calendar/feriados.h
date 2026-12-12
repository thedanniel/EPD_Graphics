#pragma once
#include <stdint.h>

// Feriados nacionais (e datas móveis) de um mês, em ordem de dia.
struct Feriado {
  uint8_t dia;
  const char *nome;
};

constexpr int MAX_FERIADOS_MES = 8;

bool anoBissexto(int ano);
int diasNoMes(int mes, int ano);

// Preenche `saida` com os feriados do mês (1-12) e devolve quantos são.
int feriadosDoMes(int mes, int ano, Feriado saida[MAX_FERIADOS_MES]);

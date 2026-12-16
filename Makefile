# Makefile del Juego de la Vida
#
#   make            Compila el programa
#   make ejecutar   Compila y ejecuta con la configuración por defecto
#   make limpiar    Borra el ejecutable

CC      ?= gcc
CFLAGS  ?= -std=c99 -Wall -Wextra -pedantic -O2
PROG    := juego_de_la_vida
FUENTE  := juego_de_la_vida.c

all: $(PROG)

$(PROG): $(FUENTE)
	$(CC) $(CFLAGS) -o $@ $<

ejecutar: $(PROG)
	./$(PROG)

limpiar:
	rm -f $(PROG) $(PROG).exe

.PHONY: all ejecutar limpiar

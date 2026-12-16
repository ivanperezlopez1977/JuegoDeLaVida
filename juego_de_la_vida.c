/*
 * juego_de_la_vida.c
 *
 * Implementación del "Juego de la Vida" de John Horton Conway en C estándar (C99).
 *
 * El Juego de la Vida es un autómata celular: un tablero de células que pueden
 * estar vivas o muertas. En cada generación, el estado de cada célula se calcula
 * a partir de sus 8 vecinas siguiendo cuatro reglas:
 *
 *   1. Una célula viva con menos de 2 vecinas vivas muere (soledad).
 *   2. Una célula viva con 2 o 3 vecinas vivas sobrevive.
 *   3. Una célula viva con más de 3 vecinas vivas muere (superpoblación).
 *   4. Una célula muerta con exactamente 3 vecinas vivas nace (reproducción).
 *
 * El tablero es toroidal: los bordes están conectados entre sí, de modo que lo
 * que sale por la derecha entra por la izquierda y lo que sale por arriba entra
 * por abajo.
 *
 * Compilación:
 *   gcc -std=c99 -Wall -Wextra -O2 -o juego_de_la_vida juego_de_la_vida.c
 *
 * Uso:
 *   juego_de_la_vida [opciones]   (ver --ayuda)
 *
 * Licencia: GPL-3.0 (ver fichero LICENSE).
 */

/* Necesario en POSIX para que <time.h> declare nanosleep() en modo C99 estricto.
   Debe definirse antes de incluir cualquier cabecera. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 199309L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ------------------------------------------------------------------------- */
/* Funciones dependientes del sistema operativo                              */
/* ------------------------------------------------------------------------- */

#ifdef _WIN32
#include <windows.h>

/* Pausa la ejecución durante 'ms' milisegundos. */
static void dormir_ms(int ms)
{
    Sleep((DWORD)ms);
}

/*
 * Activa el procesamiento de secuencias de escape ANSI en la consola de
 * Windows (necesario para borrar la pantalla y mover el cursor) y fija la
 * página de códigos a UTF-8 para poder mostrar los caracteres de bloque.
 */
static void preparar_consola(void)
{
    HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD modo = 0;

    if (salida != INVALID_HANDLE_VALUE && GetConsoleMode(salida, &modo)) {
        SetConsoleMode(salida, modo | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
    SetConsoleOutputCP(CP_UTF8);
}
#else
/* En sistemas POSIX (Linux, macOS...) se usa nanosleep (declarado en time.h). */

static void dormir_ms(int ms)
{
    struct timespec t;
    t.tv_sec = ms / 1000;
    t.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&t, NULL);
}

/* Los terminales POSIX ya entienden ANSI: no hay nada que preparar. */
static void preparar_consola(void)
{
}
#endif

/* ------------------------------------------------------------------------- */
/* Constantes y tipos                                                        */
/* ------------------------------------------------------------------------- */

#define ANCHO_POR_DEFECTO      60
#define ALTO_POR_DEFECTO       30
#define GENERACIONES_DEFECTO    0   /* 0 = infinitas */
#define RETARDO_POR_DEFECTO   100   /* milisegundos entre generaciones */
#define DENSIDAD_POR_DEFECTO   25   /* % de células vivas en modo aleatorio */

/* Secuencias de escape ANSI usadas para dibujar en el terminal. */
#define ANSI_BORRAR_PANTALLA  "\x1b[2J"
#define ANSI_CURSOR_INICIO    "\x1b[H"
#define ANSI_OCULTAR_CURSOR   "\x1b[?25l"
#define ANSI_MOSTRAR_CURSOR   "\x1b[?25h"

/* Representación visual de cada célula (dos caracteres para que sea cuadrada). */
#define CELULA_VIVA   "\xe2\x96\x88\xe2\x96\x88"   /* "██" en UTF-8 */
#define CELULA_MUERTA "  "

/*
 * El tablero se guarda como un vector unidimensional de ancho * alto bytes.
 * La célula (fila, columna) está en la posición fila * ancho + columna.
 * Un valor 1 indica célula viva y 0 célula muerta.
 */
typedef struct {
    int ancho;
    int alto;
    unsigned char *celdas;
} Tablero;

/* Patrones iniciales disponibles. */
typedef enum {
    PATRON_ALEATORIO,
    PATRON_PLANEADOR,
    PATRON_CANON,
    PATRON_PULSAR,
    PATRON_R_PENTOMINO
} Patron;

/* Opciones de configuración leídas de la línea de comandos. */
typedef struct {
    int ancho;
    int alto;
    int generaciones;
    int retardo_ms;
    int densidad;
    unsigned int semilla;
    Patron patron;
} Configuracion;

/* ------------------------------------------------------------------------- */
/* Gestión del tablero                                                       */
/* ------------------------------------------------------------------------- */

/*
 * Reserva memoria para un tablero de ancho x alto con todas las células
 * muertas. Devuelve 0 si todo fue bien y -1 si no hay memoria suficiente.
 */
static int tablero_crear(Tablero *t, int ancho, int alto)
{
    t->ancho = ancho;
    t->alto = alto;
    /* calloc inicializa la memoria a cero: todas las células empiezan muertas. */
    t->celdas = calloc((size_t)ancho * (size_t)alto, sizeof(unsigned char));
    return t->celdas != NULL ? 0 : -1;
}

/* Libera la memoria del tablero. */
static void tablero_destruir(Tablero *t)
{
    free(t->celdas);
    t->celdas = NULL;
}

/*
 * Devuelve el estado de la célula (fila, columna). Las coordenadas se
 * "envuelven" alrededor del tablero (topología toroidal), así que se admiten
 * valores negativos o mayores que el tamaño.
 */
static int tablero_obtener(const Tablero *t, int fila, int columna)
{
    /* Sumar el tamaño antes del módulo evita resultados negativos. */
    fila = (fila % t->alto + t->alto) % t->alto;
    columna = (columna % t->ancho + t->ancho) % t->ancho;
    return t->celdas[fila * t->ancho + columna];
}

/* Fija el estado de la célula (fila, columna), también con envoltura toroidal. */
static void tablero_poner(Tablero *t, int fila, int columna, int viva)
{
    fila = (fila % t->alto + t->alto) % t->alto;
    columna = (columna % t->ancho + t->ancho) % t->ancho;
    t->celdas[fila * t->ancho + columna] = (unsigned char)(viva ? 1 : 0);
}

/* Cuenta cuántas de las 8 células vecinas de (fila, columna) están vivas. */
static int contar_vecinas(const Tablero *t, int fila, int columna)
{
    int vecinas = 0;
    int df, dc;

    for (df = -1; df <= 1; df++) {
        for (dc = -1; dc <= 1; dc++) {
            if (df == 0 && dc == 0) {
                continue; /* La propia célula no cuenta como vecina. */
            }
            vecinas += tablero_obtener(t, fila + df, columna + dc);
        }
    }
    return vecinas;
}

/*
 * Calcula la siguiente generación a partir de 'actual' y la escribe en
 * 'siguiente'. Se usan dos tableros porque todas las células deben cambiar
 * a la vez: si se modificara el tablero mientras se recorre, las células ya
 * actualizadas alterarían el recuento de vecinas de las demás.
 */
static void siguiente_generacion(const Tablero *actual, Tablero *siguiente)
{
    int fila, columna;

    for (fila = 0; fila < actual->alto; fila++) {
        for (columna = 0; columna < actual->ancho; columna++) {
            int vecinas = contar_vecinas(actual, fila, columna);
            int viva = tablero_obtener(actual, fila, columna);
            int nueva;

            if (viva) {
                /* Reglas 1, 2 y 3: sobrevive sólo con 2 o 3 vecinas. */
                nueva = (vecinas == 2 || vecinas == 3);
            } else {
                /* Regla 4: nace con exactamente 3 vecinas. */
                nueva = (vecinas == 3);
            }
            tablero_poner(siguiente, fila, columna, nueva);
        }
    }
}

/* Devuelve el número total de células vivas del tablero. */
static int contar_vivas(const Tablero *t)
{
    int total = 0;
    int i, n = t->ancho * t->alto;

    for (i = 0; i < n; i++) {
        total += t->celdas[i];
    }
    return total;
}

/* Devuelve 1 si los dos tableros (del mismo tamaño) son idénticos. */
static int tableros_iguales(const Tablero *a, const Tablero *b)
{
    return memcmp(a->celdas, b->celdas, (size_t)a->ancho * (size_t)a->alto) == 0;
}

/* ------------------------------------------------------------------------- */
/* Patrones iniciales                                                        */
/* ------------------------------------------------------------------------- */

/*
 * Coloca en el tablero un patrón descrito como un array de cadenas, donde
 * '#' (u 'O') representa una célula viva y cualquier otro carácter una muerta.
 * (fila0, col0) es la esquina superior izquierda donde se dibuja.
 */
static void colocar_patron(Tablero *t, const char *const *lineas, int num_lineas,
                           int fila0, int col0)
{
    int f, c;

    for (f = 0; f < num_lineas; f++) {
        for (c = 0; lineas[f][c] != '\0'; c++) {
            if (lineas[f][c] == '#' || lineas[f][c] == 'O') {
                tablero_poner(t, fila0 + f, col0 + c, 1);
            }
        }
    }
}

/* Rellena el tablero al azar con la densidad (porcentaje) indicada. */
static void patron_aleatorio(Tablero *t, int densidad)
{
    int i, n = t->ancho * t->alto;

    for (i = 0; i < n; i++) {
        t->celdas[i] = (unsigned char)((rand() % 100) < densidad);
    }
}

/* Inicializa el tablero con el patrón elegido en la configuración. */
static void inicializar_patron(Tablero *t, const Configuracion *cfg)
{
    /* Planeador (glider): la nave espacial más pequeña, avanza en diagonal. */
    static const char *const planeador[] = {
        ".#.",
        "..#",
        "###"
    };

    /* Cañón de planeadores de Gosper: dispara un planeador cada 30 generaciones. */
    static const char *const canon[] = {
        "........................#...........",
        "......................#.#...........",
        "............##......##............##",
        "...........#...#....##............##",
        "##........#.....#...##..............",
        "##........#...#.##....#.#...........",
        "..........#.....#.......#...........",
        "...........#...#....................",
        "............##......................"
    };

    /* Púlsar: oscilador de periodo 3. */
    static const char *const pulsar[] = {
        "..###...###..",
        ".............",
        "#....#.#....#",
        "#....#.#....#",
        "#....#.#....#",
        "..###...###..",
        ".............",
        "..###...###..",
        "#....#.#....#",
        "#....#.#....#",
        "#....#.#....#",
        ".............",
        "..###...###.."
    };

    /* R-pentominó: 5 células que tardan 1103 generaciones en estabilizarse. */
    static const char *const r_pentomino[] = {
        ".##",
        "##.",
        ".#."
    };

    /* Centro del tablero, usado para colocar los patrones pequeños. */
    int cf = t->alto / 2;
    int cc = t->ancho / 2;

    switch (cfg->patron) {
    case PATRON_PLANEADOR:
        colocar_patron(t, planeador, 3, 1, 1);
        break;
    case PATRON_CANON:
        colocar_patron(t, canon, 9, 1, 1);
        break;
    case PATRON_PULSAR:
        colocar_patron(t, pulsar, 13, cf - 6, cc - 6);
        break;
    case PATRON_R_PENTOMINO:
        colocar_patron(t, r_pentomino, 3, cf - 1, cc - 1);
        break;
    case PATRON_ALEATORIO:
    default:
        patron_aleatorio(t, cfg->densidad);
        break;
    }
}

/* ------------------------------------------------------------------------- */
/* Dibujo                                                                    */
/* ------------------------------------------------------------------------- */

/*
 * Dibuja el tablero en el terminal. Para evitar parpadeos, en lugar de borrar
 * la pantalla en cada generación se mueve el cursor a la esquina superior
 * izquierda y se sobrescribe todo. Además se construye la salida completa en
 * un búfer y se escribe de una sola vez.
 */
static void dibujar(const Tablero *t, int generacion, char *bufer, size_t tam_bufer)
{
    size_t pos = 0;
    int fila, columna;

    /* Pequeña macro para añadir una cadena al búfer sin desbordarlo. */
#define AGREGAR(s)                                              \
    do {                                                        \
        size_t largo_ = strlen(s);                              \
        if (pos + largo_ < tam_bufer) {                         \
            memcpy(bufer + pos, (s), largo_);                   \
            pos += largo_;                                      \
        }                                                       \
    } while (0)

    AGREGAR(ANSI_CURSOR_INICIO);

    /* Borde superior. */
    AGREGAR("+");
    for (columna = 0; columna < t->ancho; columna++) {
        AGREGAR("--");
    }
    AGREGAR("+\n");

    /* Contenido del tablero con bordes laterales. */
    for (fila = 0; fila < t->alto; fila++) {
        AGREGAR("|");
        for (columna = 0; columna < t->ancho; columna++) {
            AGREGAR(tablero_obtener(t, fila, columna) ? CELULA_VIVA : CELULA_MUERTA);
        }
        AGREGAR("|\n");
    }

    /* Borde inferior. */
    AGREGAR("+");
    for (columna = 0; columna < t->ancho; columna++) {
        AGREGAR("--");
    }
    AGREGAR("+\n");

#undef AGREGAR

    bufer[pos] = '\0';
    fputs(bufer, stdout);
    printf("Generación: %-8d Células vivas: %-8d (Ctrl+C para salir)\n",
           generacion, contar_vivas(t));
    fflush(stdout);
}

/* ------------------------------------------------------------------------- */
/* Línea de comandos                                                         */
/* ------------------------------------------------------------------------- */

/* Muestra la ayuda de uso del programa. */
static void mostrar_ayuda(const char *programa)
{
    printf("Juego de la Vida de Conway\n\n");
    printf("Uso: %s [opciones]\n\n", programa);
    printf("Opciones:\n");
    printf("  -a, --ancho N          Ancho del tablero (por defecto %d)\n", ANCHO_POR_DEFECTO);
    printf("  -l, --alto N           Alto del tablero (por defecto %d)\n", ALTO_POR_DEFECTO);
    printf("  -g, --generaciones N   Número de generaciones, 0 = infinitas (por defecto %d)\n",
           GENERACIONES_DEFECTO);
    printf("  -r, --retardo MS       Milisegundos entre generaciones (por defecto %d)\n",
           RETARDO_POR_DEFECTO);
    printf("  -d, --densidad P       %% de células vivas en modo aleatorio (por defecto %d)\n",
           DENSIDAD_POR_DEFECTO);
    printf("  -s, --semilla N        Semilla del generador aleatorio (por defecto, la hora)\n");
    printf("  -p, --patron NOMBRE    aleatorio | planeador | canon | pulsar | r-pentomino\n");
    printf("  -h, --ayuda            Muestra esta ayuda\n");
}

/* Convierte un nombre de patrón en su valor del enumerado. Devuelve -1 si no existe. */
static int analizar_patron(const char *nombre, Patron *patron)
{
    if (strcmp(nombre, "aleatorio") == 0)        *patron = PATRON_ALEATORIO;
    else if (strcmp(nombre, "planeador") == 0)   *patron = PATRON_PLANEADOR;
    else if (strcmp(nombre, "canon") == 0)       *patron = PATRON_CANON;
    else if (strcmp(nombre, "pulsar") == 0)      *patron = PATRON_PULSAR;
    else if (strcmp(nombre, "r-pentomino") == 0) *patron = PATRON_R_PENTOMINO;
    else return -1;
    return 0;
}

/*
 * Convierte una cadena en entero comprobando que sea un número válido dentro
 * del rango [minimo, maximo]. Devuelve 0 si es correcto y -1 en caso contrario.
 */
static int analizar_entero(const char *texto, int minimo, int maximo, int *valor)
{
    char *fin;
    long n = strtol(texto, &fin, 10);

    if (*texto == '\0' || *fin != '\0' || n < minimo || n > maximo) {
        return -1;
    }
    *valor = (int)n;
    return 0;
}

/*
 * Lee los argumentos de la línea de comandos y rellena la configuración.
 * Devuelve 0 si se debe ejecutar la simulación, 1 si sólo se mostró la ayuda
 * y -1 si hubo un error.
 */
static int analizar_argumentos(int argc, char **argv, Configuracion *cfg)
{
    int i;

    /* Valores por defecto. */
    cfg->ancho = ANCHO_POR_DEFECTO;
    cfg->alto = ALTO_POR_DEFECTO;
    cfg->generaciones = GENERACIONES_DEFECTO;
    cfg->retardo_ms = RETARDO_POR_DEFECTO;
    cfg->densidad = DENSIDAD_POR_DEFECTO;
    cfg->semilla = (unsigned int)time(NULL);
    cfg->patron = PATRON_ALEATORIO;

    for (i = 1; i < argc; i++) {
        const char *opt = argv[i];
        const char *valor = (i + 1 < argc) ? argv[i + 1] : NULL;
        int semilla;
        int ok = 0;

        if (strcmp(opt, "-h") == 0 || strcmp(opt, "--ayuda") == 0) {
            mostrar_ayuda(argv[0]);
            return 1;
        }

        /* El resto de opciones necesitan un valor a continuación. */
        if (valor == NULL) {
            fprintf(stderr, "Error: falta el valor de la opción '%s' o no es válida.\n", opt);
            return -1;
        }

        if (strcmp(opt, "-a") == 0 || strcmp(opt, "--ancho") == 0) {
            ok = analizar_entero(valor, 3, 1000, &cfg->ancho);
        } else if (strcmp(opt, "-l") == 0 || strcmp(opt, "--alto") == 0) {
            ok = analizar_entero(valor, 3, 1000, &cfg->alto);
        } else if (strcmp(opt, "-g") == 0 || strcmp(opt, "--generaciones") == 0) {
            ok = analizar_entero(valor, 0, 100000000, &cfg->generaciones);
        } else if (strcmp(opt, "-r") == 0 || strcmp(opt, "--retardo") == 0) {
            ok = analizar_entero(valor, 0, 10000, &cfg->retardo_ms);
        } else if (strcmp(opt, "-d") == 0 || strcmp(opt, "--densidad") == 0) {
            ok = analizar_entero(valor, 0, 100, &cfg->densidad);
        } else if (strcmp(opt, "-s") == 0 || strcmp(opt, "--semilla") == 0) {
            ok = analizar_entero(valor, 0, 2147483647, &semilla);
            cfg->semilla = (unsigned int)semilla;
        } else if (strcmp(opt, "-p") == 0 || strcmp(opt, "--patron") == 0) {
            ok = analizar_patron(valor, &cfg->patron);
        } else {
            fprintf(stderr, "Error: opción desconocida '%s'. Use --ayuda.\n", opt);
            return -1;
        }

        if (ok != 0) {
            fprintf(stderr, "Error: valor no válido '%s' para la opción '%s'.\n", valor, opt);
            return -1;
        }
        i++; /* Saltamos el valor que acabamos de consumir. */
    }
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Programa principal                                                        */
/* ------------------------------------------------------------------------- */

int main(int argc, char **argv)
{
    Configuracion cfg;
    Tablero actual, siguiente;
    char *bufer;
    size_t tam_bufer;
    int generacion;
    int resultado;

    resultado = analizar_argumentos(argc, argv, &cfg);
    if (resultado != 0) {
        return resultado > 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    srand(cfg.semilla);

    /* Creamos los dos tableros: el actual y el de la siguiente generación. */
    if (tablero_crear(&actual, cfg.ancho, cfg.alto) != 0 ||
        tablero_crear(&siguiente, cfg.ancho, cfg.alto) != 0) {
        fprintf(stderr, "Error: no hay memoria suficiente para el tablero.\n");
        tablero_destruir(&actual);
        return EXIT_FAILURE;
    }

    /*
     * Búfer de dibujo: cada célula ocupa como máximo 6 bytes ("██" en UTF-8),
     * más los bordes, saltos de línea y secuencias de escape.
     */
    tam_bufer = (size_t)(cfg.ancho * 6 + 8) * (size_t)(cfg.alto + 2) + 64;
    bufer = malloc(tam_bufer);
    if (bufer == NULL) {
        fprintf(stderr, "Error: no hay memoria suficiente para el búfer de dibujo.\n");
        tablero_destruir(&actual);
        tablero_destruir(&siguiente);
        return EXIT_FAILURE;
    }

    inicializar_patron(&actual, &cfg);

    preparar_consola();
    printf(ANSI_BORRAR_PANTALLA ANSI_OCULTAR_CURSOR);

    /* Bucle principal de la simulación. */
    for (generacion = 0; cfg.generaciones == 0 || generacion <= cfg.generaciones; generacion++) {
        Tablero temporal;

        dibujar(&actual, generacion, bufer, tam_bufer);

        siguiente_generacion(&actual, &siguiente);

        /* Si el tablero ya no cambia, la simulación ha llegado a un estado estable. */
        if (tableros_iguales(&actual, &siguiente)) {
            printf("El tablero se ha estabilizado en la generación %d.\n", generacion);
            break;
        }

        /*
         * Intercambiamos los tableros en lugar de copiar: el que era
         * "siguiente" pasa a ser el "actual" y viceversa.
         */
        temporal = actual;
        actual = siguiente;
        siguiente = temporal;

        dormir_ms(cfg.retardo_ms);
    }

    printf(ANSI_MOSTRAR_CURSOR);
    fflush(stdout);

    free(bufer);
    tablero_destruir(&actual);
    tablero_destruir(&siguiente);
    return EXIT_SUCCESS;
}

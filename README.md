# Juego de la Vida en C

Implementación en C99 del **Juego de la Vida** de John Horton Conway, un autómata celular que se ejecuta en el terminal. Funciona en Windows, Linux y macOS y no necesita bibliotecas externas.

```
+--------------------+
|                    |
|      ██            |
|        ██          |
|    ██████          |
|                    |
+--------------------+
Generación: 0        Células vivas: 5
```

## Reglas

El tablero es una cuadrícula de células que pueden estar **vivas** o **muertas**. En cada generación, cada célula mira a sus 8 vecinas y cambia de estado a la vez que todas las demás:

| Estado actual | Vecinas vivas | Siguiente estado | Motivo         |
|---------------|---------------|------------------|----------------|
| Viva          | 0 – 1         | Muerta           | Soledad        |
| Viva          | 2 – 3         | Viva             | Supervivencia  |
| Viva          | 4 – 8         | Muerta           | Superpoblación |
| Muerta        | 3             | Viva             | Reproducción   |

El tablero es **toroidal**: los bordes opuestos están conectados, así que un patrón que sale por un lado vuelve a entrar por el contrario.

## Compilación

Hace falta un compilador de C (GCC, Clang, MinGW o MSVC).

Con `make`:

```bash
make
```

O a mano:

```bash
gcc -std=c99 -Wall -Wextra -O2 -o juego_de_la_vida juego_de_la_vida.c
```

En Windows con Visual Studio (Developer Command Prompt):

```bat
cl /O2 juego_de_la_vida.c
```

## Uso

```bash
./juego_de_la_vida [opciones]
```

| Opción                     | Descripción                                          | Por defecto |
|----------------------------|------------------------------------------------------|-------------|
| `-a`, `--ancho N`          | Ancho del tablero (3–1000)                           | 60          |
| `-l`, `--alto N`           | Alto del tablero (3–1000)                            | 30          |
| `-g`, `--generaciones N`   | Número de generaciones (`0` = infinitas)             | 0           |
| `-r`, `--retardo MS`       | Milisegundos entre generaciones                      | 100         |
| `-d`, `--densidad P`       | Porcentaje de células vivas en el modo aleatorio     | 25          |
| `-s`, `--semilla N`        | Semilla aleatoria (para repetir una partida)         | la hora     |
| `-p`, `--patron NOMBRE`    | Patrón inicial (ver abajo)                           | aleatorio   |
| `-h`, `--ayuda`            | Muestra la ayuda                                     |             |

Pulsa **Ctrl+C** para salir. La simulación también se detiene sola si el tablero deja de cambiar.

### Patrones incluidos

| Nombre        | Descripción                                                              |
|---------------|--------------------------------------------------------------------------|
| `aleatorio`   | Rellena el tablero al azar según la densidad indicada                    |
| `planeador`   | *Glider*: la nave más pequeña, se desplaza en diagonal                   |
| `canon`       | Cañón de planeadores de Gosper: lanza un planeador cada 30 generaciones  |
| `pulsar`      | Oscilador de periodo 3                                                   |
| `r-pentomino` | 5 células que tardan 1103 generaciones en estabilizarse                  |

### Ejemplos

```bash
# Tablero aleatorio con un 35 % de células vivas
./juego_de_la_vida -d 35

# Cañón de Gosper en un tablero grande y más rápido
./juego_de_la_vida -p canon -a 80 -l 40 -r 50

# Repetir exactamente la misma partida aleatoria
./juego_de_la_vida -s 1234 -g 500
```

> **Consejo:** si el tablero no cabe en la ventana, reduce `--ancho` y `--alto`; cada célula ocupa dos columnas del terminal para que se vea cuadrada.

## Estructura del código

Todo el programa está en [`juego_de_la_vida.c`](juego_de_la_vida.c), comentado y dividido en secciones:

- **Funciones del sistema operativo**: pausa (`Sleep` / `nanosleep`) y activación de los colores ANSI en la consola de Windows.
- **Gestión del tablero**: creación, acceso con envoltura toroidal, recuento de vecinas y cálculo de la siguiente generación.
- **Patrones iniciales**: los patrones se describen como texto (`#` = viva), lo que facilita añadir otros nuevos.
- **Dibujo**: la salida se arma en un búfer y se escribe de una vez, moviendo el cursor al inicio en lugar de borrar la pantalla, para evitar parpadeos.
- **Línea de comandos**: lectura y validación de opciones.
- **`main`**: bucle de la simulación con doble búfer (se intercambian los tableros actual y siguiente en lugar de copiarlos).

### Añadir un patrón nuevo

1. Añade un valor al enumerado `Patron`.
2. Declara el dibujo como array de cadenas dentro de `inicializar_patron()` y añade su `case`.
3. Añade el nombre en `analizar_patron()` y en `mostrar_ayuda()`.

## Referencias bibliográficas

### El Juego de la Vida

1. Gardner, M. (1970). «Mathematical Games: The fantastic combinations of John Conway's new solitaire game "life"». *Scientific American*, 223(4), 120–123. Es el artículo que dio a conocer el juego.
2. Gardner, M. (1971). «Mathematical Games: On cellular automata, self-reproduction, the Garden of Eden and the game "life"». *Scientific American*, 224(2), 112–117.
3. Gardner, M. (1983). *Wheels, Life, and Other Mathematical Amusements*. W. H. Freeman. Recopila y amplía sus columnas sobre el juego.
4. Berlekamp, E. R., Conway, J. H. y Guy, R. K. (1982). *Winning Ways for your Mathematical Plays*, vol. 2, cap. 25: «What Is Life?». Academic Press. (2.ª ed., A K Peters, 2001–2004).
5. Poundstone, W. (1985). *The Recursive Universe: Cosmic Complexity and the Limits of Scientific Knowledge*. William Morrow.
6. Rendell, P. (2002). «Turing Universality of the Game of Life». En A. Adamatzky (ed.), *Collision-Based Computing* (pp. 513–539). Springer.
7. Johnston, N. y Greene, D. (2022). *Conway's Game of Life: Mathematics and Construction*. Disponible en <https://conwaylife.com/book/>.
8. Wikipedia. «Juego de la vida». <https://es.wikipedia.org/wiki/Juego_de_la_vida>

### Patrones incluidos

| Patrón        | Origen                                                                                     | Referencia |
|---------------|--------------------------------------------------------------------------------------------|------------|
| Planeador     | Descubierto por Richard K. Guy en 1969–1970, en el grupo de Conway en Cambridge             | Gardner (1970); LifeWiki: <https://conwaylife.com/wiki/Glider> |
| Cañón de Gosper | Descubierto por Bill Gosper (MIT) en noviembre de 1970; fue el primer patrón de crecimiento infinito conocido | Gardner (1971); LifeWiki: <https://conwaylife.com/wiki/Gosper_glider_gun> |
| Púlsar        | Descubierto por John Conway en 1970                                                        | Gardner (1970); LifeWiki: <https://conwaylife.com/wiki/Pulsar> |
| R-pentominó   | Estudiado por Conway desde 1969; se estabiliza en la generación 1103                       | Gardner (1970); LifeWiki: <https://conwaylife.com/wiki/R-pentomino> |

La [LifeWiki](https://conwaylife.com/wiki/) es la referencia comunitaria más completa sobre patrones del Juego de la Vida.

## Licencia

Distribuido bajo la licencia **GNU GPL v3**. Consulta el fichero [LICENSE](LICENSE).

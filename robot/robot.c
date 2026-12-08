#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#define SIZE 50 // cambiar a 30

// Tipos de celda
#define EMPTY 0
#define WALL 1
#define POISON 2
#define LIGHT 3
#define ROBOT 4

// Configuración del mundo
#define WALL_PERCENT 8   // % de celdas que serán paredes
#define POISON_PERCENT 4 // % de celdas que serán veneno
#define NUM_WALLS (SIZE * SIZE * WALL_PERCENT / 100)
#define NUM_POISON (SIZE * SIZE * POISON_PERCENT / 100)
#define LIGHT_RADIUS 10         // qué tan lejos "se siente" la señal
#define POISON_DETECT 70        // % de veces que el sensor ve el veneno
#define MAX_STEPS (SIZE * SIZE) // si se pasa, el robot muere de cansancio
#define DELAY 80000             // microsegundos entre pasos

// Resultados de una ronda
#define RUNNING 0
#define REACHED 1
#define POISONED 2
#define EXHAUSTED 3
#define TRAPPED 4

// Direcciones: arriba, abajo, izquierda, derecha
const int DX[4] = {-1, 1, 0, 0};
const int DY[4] = {0, 0, -1, 1};

void init_map(int map[SIZE][SIZE]) {
  int i, j;
  for (i = 0; i < SIZE; i++) {
    for (j = 0; j < SIZE; j++) {
      map[i][j] = EMPTY;
    }
  }
}

// Busca una celda vacía al azar, pone el objeto ahí
// y regresa la posición en *x y *y
void place_random(int map[SIZE][SIZE], int obj, int *x, int *y) {
  int i, j;
  do {
    i = rand() % SIZE;
    j = rand() % SIZE;
  } while (map[i][j] != EMPTY);

  map[i][j] = obj;
  *x = i;
  *y = j;
}

void generate_world(int map[SIZE][SIZE], int visits[SIZE][SIZE], int *rx,
                    int *ry, int *lx, int *ly) {
  int k, i, j;
  int ox, oy; // posiciones que aquí no nos importan

  init_map(map);

  for (k = 0; k < NUM_WALLS; k++) {
    place_random(map, WALL, &ox, &oy);
  }
  for (k = 0; k < NUM_POISON; k++) {
    place_random(map, POISON, &ox, &oy);
  }
  place_random(map, LIGHT, lx, ly);
  place_random(map, ROBOT, rx, ry);

  // Memoria del robot: cuántas veces ha pisado cada celda
  for (i = 0; i < SIZE; i++) {
    for (j = 0; j < SIZE; j++) {
      visits[i][j] = 0;
    }
  }
  visits[*rx][*ry] = 1;
}

void print_map(int map[SIZE][SIZE], int tries, int wins, int deaths,
               int steps) {
  // Armamos todo en un buffer y lo imprimimos de golpe (menos parpadeo)
  static char buf[SIZE * (SIZE + 1) + 1];
  int i, j, k = 0;

  for (i = 0; i < SIZE; i++) {
    for (j = 0; j < SIZE; j++) {
      if (map[i][j] == WALL) {
        buf[k++] = '#';
      } else if (map[i][j] == POISON) {
        buf[k++] = 'X';
      } else if (map[i][j] == LIGHT) {
        buf[k++] = '*';
      } else if (map[i][j] == ROBOT) {
        buf[k++] = 'R';
      } else {
        buf[k++] = '.';
      }
    }
    buf[k++] = '\n';
  }
  buf[k] = '\0';

  printf("\033[H\033[J");
  fputs(buf, stdout);
  printf("Intento: %d | Exitos: %d | Muertes: %d | Pasos: %d/%d\n", tries, wins,
         deaths, steps, MAX_STEPS);
}

// SENSOR 1: ¿se puede pasar a la celda vecina en la dirección dir?
// Regresa 1 si está bloqueada (fuera del mapa, pared, o veneno detectado)
int obstacle_sensor(int map[SIZE][SIZE], int x, int y, int dir) {
  int nx = x + DX[dir];
  int ny = y + DY[dir];

  if (nx < 0 || nx >= SIZE || ny < 0 || ny >= SIZE) {
    return 1;
  }
  if (map[nx][ny] == WALL) {
    return 1;
  }
  if (map[nx][ny] == POISON && rand() % 100 < POISON_DETECT) {
    return 1;
  }
  return 0;
}

// SENSOR 2: intensidad de la señal de la luz en la celda (x, y)
// 0 si está fuera del radio; entre más cerca, más fuerte
int light_sensor(int x, int y, int lx, int ly) {
  int dist = abs(x - lx) + abs(y - ly);

  if (dist > LIGHT_RADIUS) {
    return 0;
  }
  return LIGHT_RADIUS - dist + 1;
}

// Elige la mejor dirección (0 a 3), o -1 si está atrapado
int decide_move(int map[SIZE][SIZE], int visits[SIZE][SIZE], int x, int y,
                int lx, int ly) {
  int d, nx, ny, score;
  int best = -1;
  int best_score = -100000;

  for (d = 0; d < 4; d++) {
    if (obstacle_sensor(map, x, y, d)) {
      continue;
    }
    nx = x + DX[d];
    ny = y + DY[d];

    // Más señal = mejor. Celdas ya pisadas = peor. Un poco de azar para
    // romper empates y no ciclarse.
    score = light_sensor(nx, ny, lx, ly) * 10 - visits[nx][ny] * 3 + rand() % 3;

    if (score > best_score) {
      best_score = score;
      best = d;
    }
  }
  return best;
}

// Mueve el robot y regresa lo que había en la celda destino
int move_robot(int map[SIZE][SIZE], int visits[SIZE][SIZE], int *x, int *y,
               int dir) {
  int nx = *x + DX[dir];
  int ny = *y + DY[dir];
  int cell = map[nx][ny];

  map[*x][*y] = EMPTY;
  map[nx][ny] = ROBOT;
  *x = nx;
  *y = ny;
  visits[nx][ny]++;

  return cell;
}

void show_result(int state) {
  if (state == REACHED) {
    printf("El robot llego a la luz!\n");
  } else if (state == POISONED) {
    printf("El robot murio envenenado :(\n");
  } else if (state == EXHAUSTED) {
    printf("El robot murio de cansancio :(\n");
  } else if (state == TRAPPED) {
    printf("El robot quedo atrapado :(\n");
  }
}

// Juega una ronda completa y regresa cómo terminó
int play_round(int map[SIZE][SIZE], int visits[SIZE][SIZE], int tries, int wins,
               int deaths) {
  int rx, ry, lx, ly;
  int steps = 0;
  int state = RUNNING;
  int dir, cell;

  generate_world(map, visits, &rx, &ry, &lx, &ly);

  while (state == RUNNING) {
    print_map(map, tries, wins, deaths, steps);
    usleep(DELAY);

    dir = decide_move(map, visits, rx, ry, lx, ly);

    if (dir == -1) {
      state = TRAPPED;
    } else {
      cell = move_robot(map, visits, &rx, &ry, dir);
      steps++;

      if (cell == LIGHT) {
        state = REACHED;
      } else if (cell == POISON) {
        state = POISONED;
      } else if (steps >= MAX_STEPS) {
        state = EXHAUSTED;
      }
    }
  }

  print_map(map, tries, wins, deaths, steps);
  return state;
}

int main(void) {
  int world[SIZE][SIZE];
  int visits[SIZE][SIZE];
  int tries = 0, wins = 0, deaths = 0;
  int state;

  srand(time(NULL));

  while (1) {
    tries++;
    state = play_round(world, visits, tries, wins, deaths);

    if (state == REACHED) {
      wins++;
    } else {
      deaths++;
    }

    show_result(state);
    sleep(2);
  }

  return 0;
}
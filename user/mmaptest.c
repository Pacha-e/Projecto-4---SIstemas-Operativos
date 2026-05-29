// Pruebas funcionales de mmap y munmap.
// Cada caso imprime su descripcion antes de ejecutar, para que sea facil
// seguir el resultado desde la shell de xv6.

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

// Banderas que el usuario pasa a mmap. Deben coincidir con las del kernel.
#define PROT_READ   0x1
#define PROT_WRITE  0x2
#define MAP_PRIVADO    0x1
#define MAP_COMPARTIDO 0x2

static const char *NOMBRE_ARCHIVO = "prueba_mmap.txt";

static void
preparar_archivo(void)
{
  int fd = open(NOMBRE_ARCHIVO, O_CREATE | O_RDWR);
  if(fd < 0){
    printf("No pude crear %s\n", NOMBRE_ARCHIVO);
    exit(1);
  }
  // Escribimos un patron facil de inspeccionar.
  char patron[64];
  for(int i = 0; i < 26; i++) patron[i] = 'A' + i;
  patron[26] = '\n';
  write(fd, patron, 27);
  close(fd);
}

static void
caso_lectura(void)
{
  printf("\n[Caso 1] Lectura de un archivo mapeado en modo solo lectura\n");
  int fd = open(NOMBRE_ARCHIVO, O_RDONLY);
  char *dir = (char*)mmap(0, 4096, PROT_READ, MAP_PRIVADO, fd, 0);
  if(dir == (char*)-1){
    printf("mmap fallo\n");
    exit(1);
  }
  printf("Primer caracter leido desde la region: %c\n", dir[0]);
  printf("Tercer caracter leido desde la region: %c\n", dir[2]);
  munmap(dir, 4096);
  close(fd);
}

static void
caso_escritura_compartida(void)
{
  printf("\n[Caso 2] Escritura sobre mapping compartido y verificacion en disco\n");
  int fd = open(NOMBRE_ARCHIVO, O_RDWR);
  char *dir = (char*)mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_COMPARTIDO, fd, 0);
  if(dir == (char*)-1){
    printf("mmap fallo\n");
    exit(1);
  }
  dir[0] = 'Z';
  munmap(dir, 4096);
  close(fd);

  // Releer el archivo de forma normal: debe haber visto la Z.
  fd = open(NOMBRE_ARCHIVO, O_RDONLY);
  char primero;
  read(fd, &primero, 1);
  close(fd);
  printf("Tras munmap el archivo empieza por: %c (se espera Z)\n", primero);
}

static void
caso_fallo_pagina_observable(void)
{
  printf("\n[Caso 3] Multiples paginas: cada acceso a una pagina nueva dispara un fallo\n");
  int fd = open(NOMBRE_ARCHIVO, O_RDONLY);
  char *dir = (char*)mmap(0, 4096 * 3, PROT_READ, MAP_PRIVADO, fd, 0);
  if(dir == (char*)-1){
    printf("mmap fallo\n");
    exit(1);
  }
  // Cada lectura toca una pagina distinta.
  volatile char a = dir[0];
  volatile char b = dir[4096];
  volatile char c = dir[4096 * 2];
  printf("Lecturas dispersas OK: %c %c %c\n", a, b, c);
  munmap(dir, 4096 * 3);
  close(fd);
}

static void
caso_fork_hereda(void)
{
  printf("\n[Caso 4] Herencia tras fork: el hijo ve el mismo mapping\n");
  int fd = open(NOMBRE_ARCHIVO, O_RDONLY);
  char *dir = (char*)mmap(0, 4096, PROT_READ, MAP_PRIVADO, fd, 0);
  if(dir == (char*)-1){
    printf("mmap fallo\n");
    exit(1);
  }
  int pid = fork();
  if(pid == 0){
    printf("Hijo leyo: %c\n", dir[0]);
    exit(0);
  } else {
    wait(0);
    printf("Padre leyo: %c\n", dir[0]);
  }
  munmap(dir, 4096);
  close(fd);
}

int
main(void)
{
  preparar_archivo();
  caso_lectura();
  caso_escritura_compartida();
  caso_fallo_pagina_observable();
  caso_fork_hereda();
  printf("\nTodas las pruebas terminaron sin abortar.\n");
  exit(0);
}

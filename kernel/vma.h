// Definiciones de las regiones de memoria mapeadas con mmap.
// Cada proceso mantiene un arreglo de hasta MAX_REGIONES.

#ifndef VMA_H
#define VMA_H

#include "types.h"

#define MAX_REGIONES 16

// Banderas de proteccion que recibe mmap (compatibles con POSIX basico).
#define PROT_NONE   0x0
#define PROT_READ   0x1
#define PROT_WRITE  0x2
#define PROT_EXEC   0x4

// Banderas de comportamiento del mapping.
#define MAP_PRIVADO    0x1
#define MAP_COMPARTIDO 0x2

struct file;

// Una entrada del arreglo de regiones.
struct region_memoria {
  int            usada;       // 0 si la entrada esta libre, 1 si esta en uso.
  uint64         direccion;   // Direccion virtual inicial del mapping.
  uint64         longitud;    // Tamano en bytes (multiplo de PGSIZE).
  int            prot;        // Permisos solicitados (PROT_*).
  int            banderas;    // MAP_PRIVADO o MAP_COMPARTIDO.
  struct file   *archivo;     // Archivo respaldo del mapping.
  uint64         desplazamiento; // Offset dentro del archivo.
};

#endif

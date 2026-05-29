// Operaciones basicas sobre el arreglo de regiones de un proceso.
// Estas funciones no asignan ni liberan memoria fisica; solo trabajan
// sobre el arreglo logico.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "vma.h"
#include "defs.h"

// Devuelve un puntero a la primera entrada libre del arreglo del proceso,
// o 0 si todas estan ocupadas.
struct region_memoria*
buscar_region_libre(struct proc *p)
{
  for(int i = 0; i < MAX_REGIONES; i++){
    if(!p->regiones[i].usada)
      return &p->regiones[i];
  }
  return 0;
}

// Devuelve la region que contiene la direccion virtual va, o 0 si ninguna.
struct region_memoria*
buscar_region_por_direccion(struct proc *p, uint64 va)
{
  for(int i = 0; i < MAX_REGIONES; i++){
    struct region_memoria *r = &p->regiones[i];
    if(r->usada && va >= r->direccion && va < r->direccion + r->longitud)
      return r;
  }
  return 0;
}

// Calcula una direccion virtual libre para un mapping de longitud bytes.
// Estrategia: descender desde TRAPFRAME, dejando un margen, buscando un
// rango contiguo que no se solape con ninguna region ya usada.
uint64
reservar_rango_virtual(struct proc *p, uint64 longitud)
{
  uint64 tope = TRAPFRAME;        // Limite superior del espacio de usuario util.
  uint64 candidato = PGROUNDDOWN(tope - longitud);

  // Bajar mientras haya colision con alguna region usada.
  int colisiona = 1;
  while(colisiona){
    colisiona = 0;
    for(int i = 0; i < MAX_REGIONES; i++){
      struct region_memoria *r = &p->regiones[i];
      if(!r->usada) continue;
      uint64 ini = r->direccion;
      uint64 fin = r->direccion + r->longitud;
      if(!(candidato + longitud <= ini || candidato >= fin)){
        candidato = PGROUNDDOWN(ini - longitud);
        colisiona = 1;
        break;
      }
    }
    // Si bajamos por debajo del tope del proceso, no hay espacio.
    if(candidato < p->sz)
      return 0;
  }
  return candidato;
}

// Traduce las banderas PROT_* a los bits PTE_* del MMU de RISC-V.
int
permisos_pte_desde_prot(int prot)
{
  int perm = PTE_U;
  if(prot & PROT_READ)  perm |= PTE_R;
  if(prot & PROT_WRITE) perm |= PTE_W;
  if(prot & PROT_EXEC)  perm |= PTE_X;
  return perm;
}

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "file.h"
#include "proc.h"
#include "vm.h"
#include "date.h"
#include "fcntl.h"
#include "vma.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}

uint64
sys_sbrk(void)
{
  int n;
  argint(0, &n);
  struct proc *p = myproc();
  uint64 addr = p->sz;
  if(n > 0) {
    if(addr + n < addr || addr + (uint64)n > TRAPFRAME) return -1;
    p->sz += n;
  } else if(n < 0) {
    if(growproc(n) < 0) return -1;
  }
  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

extern uint ticks;
extern struct spinlock tickslock;

uint64
sys_date(void)
{
  struct rtcdate r;
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);

  // Fecha base fija
  r.year = 2026;
  r.month = 2;
  r.day = 20;

  int seconds = xticks / 10;

  r.hour = 2; //(seconds / 3600) % 24;
  r.minute = 38; //(seconds / 60) % 60;
  r.second = seconds % 60;

  uint64 addr;
  argaddr(0, &addr);

  if(copyout(myproc()->pagetable, addr, (char*)&r, sizeof(r)) < 0)
    return -1;

  return 0;
}

uint64
sys_halt(void)
{
   *(uint32*)0x100000 = 0x5555;

  return 0;
}


uint64
sys_setshm(void)
{
  struct proc *p = myproc();
  p->usar_memoria_compartida = 1;
  return 0;
}

uint64
sys_getshm(void)
{
  struct proc *p = myproc();

  if(p->usar_memoria_compartida)
    return p->shm_va;

  return 0;
}

// ==========================================
// Proyecto 2 - Syscalls nuevas
// ==========================================

// Syscall basica: imprime saludo y retorna 42
uint64
sys_hello(void)
{
  printf("hello: greetings from the xv6 kernel!\n");
  return 42;
}

// Guarda la mascara de rastreo en el proceso actual
uint64
sys_trace(void)
{
  int mask;
  argint(0, &mask);
  myproc()->trace_mask = mask;
  return 0;
}

// Imprime la page table del proceso
uint64
sys_dumpvm(void)
{
  struct proc *p = myproc();
  printf("=== Page table for pid %d ===\n", p->pid);
  vmprint(p->pagetable);
  return 0;
}

// Mapea una pagina de solo lectura en la VA que pide el usuario.
// Si intenta escribir -> store page fault (scause=15)
uint64
sys_map_ro(void)
{
  uint64 va;
  argaddr(0, &va);
  struct proc *p = myproc();

  va = PGROUNDDOWN(va);  // alinear a pagina

  if(ismapped(p->pagetable, va))
    return -1;  // ya hay algo ahi

  char *mem = kalloc();
  if(mem == 0)
    return -1;
  memset(mem, 0, PGSIZE);

  // escribo un mensaje para que el usuario lo pueda leer
  char *msg = "Hola desde el kernel xv6 - pagina solo lectura";
  memmove(mem, msg, strlen(msg) + 1);

  // mapeo sin PTE_W -> no se puede escribir
  if(mappages(p->pagetable, va, PGSIZE, (uint64)mem, PTE_R | PTE_U) != 0) {
    kfree(mem);
    return -1;
  }
  p->map_ro_va = va;  // guardar para limpiar en freeproc
  return 0;
}

uint64
sys_mapzero(void)
{
  int size;
  argint(0, &size);
  if(size <= 0) return -1;
  struct proc *p = myproc();
  uint64 aligned = PGROUNDUP((uint64)size);
  p->vr.start  = p->sz;
  p->vr.size   = (int)aligned;
  p->vr.active = 1;
  p->sz       += aligned;
  return p->vr.start;
}

// ==========================================
// Proyecto 4 - Syscalls mmap/munmap
// ==========================================

// Devuelve 1 si el archivo soporta los permisos pedidos para el mapping,
// 0 si la combinacion es invalida. Un mapping compartido escribible exige
// que el archivo este abierto para escritura; cualquier mapping con lectura
// exige que el archivo sea legible.
static int
archivo_admite_prot(struct file *f, int prot, int banderas)
{
  if(f == 0 || f->type != FD_INODE)
    return 0;
  if((prot & PROT_READ) && !f->readable)
    return 0;
  if((banderas & MAP_COMPARTIDO) && (prot & PROT_WRITE) && !f->writable)
    return 0;
  return 1;
}

// Reserva una region virtual respaldada por un archivo. No asigna paginas
// fisicas: el manejador de fallos de pagina las traera bajo demanda.
uint64
sys_mmap(void)
{
  uint64 direccion_pedida;
  uint64 longitud;
  int prot;
  int banderas;
  int fd;
  uint64 desplazamiento;

  argaddr(0, &direccion_pedida);
  argaddr(1, &longitud);
  argint(2, &prot);
  argint(3, &banderas);
  argint(4, &fd);
  argaddr(5, &desplazamiento);

  // Ignoramos la direccion sugerida (siempre escogemos nosotros) pero
  // validamos el resto de los parametros antes de tocar estado.
  if(longitud == 0)
    return -1;
  if((banderas & (MAP_PRIVADO | MAP_COMPARTIDO)) == 0)
    return -1;
  if((banderas & MAP_PRIVADO) && (banderas & MAP_COMPARTIDO))
    return -1;
  if(prot & ~(PROT_READ | PROT_WRITE | PROT_EXEC))
    return -1;
  if(fd < 0 || fd >= NOFILE)
    return -1;

  struct proc *p = myproc();
  struct file *f = p->ofile[fd];
  if(!archivo_admite_prot(f, prot, banderas))
    return -1;

  uint64 longitud_alineada = PGROUNDUP(longitud);

  struct region_memoria *r = buscar_region_libre(p);
  if(r == 0)
    return -1;

  uint64 base = reservar_rango_virtual(p, longitud_alineada);
  if(base == 0)
    return -1;

  r->usada           = 1;
  r->direccion       = base;
  r->longitud        = longitud_alineada;
  r->prot            = prot;
  r->banderas        = banderas;
  r->archivo         = filedup(f);
  r->desplazamiento  = desplazamiento;

  return base;
}

// Libera una region creada por mmap. Recorre cada pagina del rango: si la
// pagina llego a materializarse, escribe de vuelta al archivo cuando el
// mapping era compartido y por ultimo la desmapea. Al terminar suelta la
// referencia al struct file y deja la entrada disponible.
uint64
sys_munmap(void)
{
  uint64 direccion;
  uint64 longitud;

  argaddr(0, &direccion);
  argaddr(1, &longitud);

  if(longitud == 0)
    return -1;
  if(direccion % PGSIZE != 0)
    return -1;

  struct proc *p = myproc();
  struct region_memoria *r = buscar_region_por_direccion(p, direccion);
  if(r == 0)
    return -1;

  // Exigimos que el rango pedido empiece en el inicio de la region y no
  // se salga de su extremo. Permitimos longitudes parciales mientras el
  // rango este alineado.
  uint64 longitud_alineada = PGROUNDUP(longitud);
  if(direccion != r->direccion)
    return -1;
  if(longitud_alineada > r->longitud)
    return -1;

  for(uint64 va = direccion; va < direccion + longitud_alineada; va += PGSIZE){
    pte_t *pte = walk(p->pagetable, va, 0);
    if(pte == 0 || (*pte & PTE_V) == 0)
      continue;

    // Si el mapping era compartido y escribible, hay que persistir la
    // pagina antes de liberarla. Usamos writei con begin_op/end_op para
    // respetar el log del FS.
    if((r->banderas & MAP_COMPARTIDO) && (r->prot & PROT_WRITE) && r->archivo){
      uint64 pa = PTE2PA(*pte);
      uint64 desplazamiento = r->desplazamiento + (va - r->direccion);
      begin_op();
      ilock(r->archivo->ip);
      writei(r->archivo->ip, 0, pa, desplazamiento, PGSIZE);
      iunlock(r->archivo->ip);
      end_op();
    }

    uvmunmap(p->pagetable, va, 1, 1);
  }

  // Cuando se desmapea la region completa liberamos la referencia al
  // archivo y reciclamos la entrada. Si fue un munmap parcial desde el
  // inicio, ajustamos el rango restante.
  if(longitud_alineada == r->longitud){
    if(r->archivo)
      fileclose(r->archivo);
    r->archivo   = 0;
    r->usada     = 0;
    r->direccion = 0;
    r->longitud  = 0;
  } else {
    r->direccion      += longitud_alineada;
    r->longitud       -= longitud_alineada;
    r->desplazamiento += longitud_alineada;
  }

  return 0;
}

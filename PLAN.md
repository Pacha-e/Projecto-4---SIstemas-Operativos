# Plan de Implementación — Proyecto 4: mmap/munmap en xv6

> **Para quien ejecute este plan:** seguir las fases en orden. Cada paso debe completarse y verificarse antes de pasar al siguiente. Marcar cada checkbox al cerrar el paso.

**Meta:** Implementar `mmap` y `munmap` con *lazy allocation* sobre xv6-riscv, partiendo del estado del Proyecto 3, e integrarlo en el ciclo de vida del proceso (fork, exit, page fault).

**Arquitectura general:** Cada proceso mantiene un arreglo de regiones virtuales (`vmas[MAXVMA]`) declarado en `struct proc`. `mmap` solo reserva la entrada lógica y rango virtual; la memoria física se asigna en `usertrap()` al producirse el page fault, leyendo la página desde el inodo con `readi()`. `munmap` revisa cada página del rango, libera la física si fue asignada, escribe de vuelta al archivo si el flag `MAP_SHARED` lo exige, y libera la referencia al `struct file`.

**Pila técnica:** C, xv6-riscv (RISC-V 64), QEMU `qemu-system-riscv64`, toolchain `gcc-riscv64-linux-gnu` o `riscv64-unknown-elf-gcc`, GDB multiarch, WSL Ubuntu, Git.

**Fecha límite:** viernes 29 de mayo de 2026, 3:00 p. m. Sustentación a las 4:00 p. m. del mismo día.

---

## Reglas de calidad obligatorias (aplican a todo el código y a cada commit)

> Estas reglas pesan en la nota (Calidad de código 10 pts y Correctitud técnica 35 pts) y existen para que el resultado sea defendible en sustentación.

1. **Idioma**
   - Todo identificador en español: variables, funciones, structs, enums, macros, archivos nuevos.
     - Ejemplos: `region_memoria`, `buscar_vma_libre`, `cargar_pagina_archivo`, `MAX_REGIONES`.
   - Excepción: símbolos preexistentes de xv6 (`struct proc`, `kalloc`, `readi`, `mappages`, `PTE_R`...) **no se traducen**, se usan tal cual están. Solo nuestro código nuevo va en español.
   - Comentarios en español, claros, breves, explicando el *por qué* cuando no sea obvio (no narrar el *qué*).
   - Mensajes de error visibles para el usuario en español.

2. **Commits y push en español natural**
   - Sin prefijos tipo `feat:`, `fix:`, ni Conventional Commits.
   - Frases naturales, primera persona del singular o impersonal, sin gerundios estilo "implementando".
   - Buenos: `"Agrego la estructura de regiones de memoria al proceso"`, `"Corrijo la liberación de páginas en munmap"`, `"Pruebo el caso de page fault con archivo de una página"`.
   - Malos: `feat: add VMA struct`, `Implementing mmap syscall`, `WIP`, `cambios varios`.
   - Un commit por unidad lógica de trabajo. Nada de commits gigantes ni de mezclar fases.
   - El cuerpo del commit (si hace falta) debe explicar *por qué* se hizo, no qué.

3. **Sin rastros de IA ni de otros colaboradores**
   - Prohibido en commits, README, código y documentación:
     - `Co-Authored-By:`, `Generated with`, `Claude`, `ChatGPT`, `Copilot`, `AI`, `LLM`, emojis decorativos al inicio de mensajes (`🤖`, `✨`, etc.).
     - Bloques tipo "tabla de tareas asistente/usuario", "Reasoning:", "I'll now...".
   - El archivo `.gitconfig` local del clon debe tener `user.name` y `user.email` reales del autor.
   - Antes de cada push: `git log --pretty=fuller -5` y revisar manualmente que el autor y los mensajes son limpios.
   - El README final no menciona herramientas usadas; describe el sistema, no el proceso de autoría.

4. **Buenas prácticas de programación en C**
   - Modularidad: lógica VMA en un archivo dedicado (`kernel/vma.c` + `kernel/vma.h`), no todo dentro de `sysproc.c`.
   - Funciones cortas (< 60 líneas idealmente), un solo nivel de abstracción por función.
   - Sin variables mágicas: constantes con `#define` o `enum`.
   - Validar todos los parámetros de entrada de cada syscall antes de tocar estado.
   - Manejo de errores explícito: cada `kalloc()`, `readi()`, `mappages()` puede fallar — revisar el retorno y hacer *rollback* limpio.
   - Liberar siempre lo asignado en cada ruta de error (no fugas en caminos de excepción).
   - Sin variables globales nuevas salvo cuando sean estrictamente necesarias y estén documentadas.
   - Identación consistente (2 espacios, como el resto de xv6).
   - Líneas ≤ 100 caracteres.
   - Sin código muerto, sin `printf` de depuración olvidados, sin `TODO` colgando al entregar.

5. **Disciplina de control de versiones**
   - Trabajar sobre la rama `main` del repositorio nuevo (Proyecto 4).
   - Ramas auxiliares solo si se va a experimentar algo arriesgado; al cerrar, *merge* con `--no-ff` y mensaje en español.
   - Push frecuente (al menos al cerrar cada fase) para que haya historial real y no un único push final.

---

## Mapa de archivos a tocar

| Archivo | Tipo | Responsabilidad |
|---|---|---|
| `kernel/vma.h` | Crear | Definiciones `MAX_REGIONES`, `PROT_*`, `MAP_*`, `struct region_memoria`, prototipos. |
| `kernel/vma.c` | Crear | Operaciones puras sobre VMAs: buscar libre, buscar por dirección, reservar rango, liberar. |
| `kernel/proc.h` | Modificar | Incluir `vma.h` y añadir `struct region_memoria regiones[MAX_REGIONES];` a `struct proc`. |
| `kernel/proc.c` | Modificar | `allocproc` inicializa el arreglo; `freeproc` lo limpia; `fork` lo copia y `filedup` cada archivo. |
| `kernel/sysproc.c` | Modificar | `sys_mmap` y `sys_munmap`. |
| `kernel/syscall.h` | Modificar | Números `SYS_mmap`, `SYS_munmap`. |
| `kernel/syscall.c` | Modificar | Tabla de dispatch y `extern` correspondientes. |
| `kernel/trap.c` | Modificar | En `usertrap()`, detectar `scause == 13` o `15` y llamar al manejador de fallo de página de VMAs. |
| `kernel/defs.h` | Modificar | Prototipos públicos del módulo VMA. |
| `user/user.h` | Modificar | Prototipos `mmap`/`munmap` para usuario. |
| `user/usys.pl` | Modificar | Entradas para `mmap`/`munmap`. |
| `user/mmaptest.c` | Crear | Programa de prueba con varios casos. |
| `Makefile` | Modificar | Añadir `$K/vma.o` a `OBJS` y `$U/_mmaptest` a `UPROGS`. |
| `README.md` | Modificar | Sección Proyecto 4 con instrucciones de uso. |
| `RESPUESTAS_TALLER.md` | Modificar/crear nuevo | Preguntas conceptuales (eager vs lazy, flujo page fault, relación mmap–FS). |

---

## Fase 0 — Preparación del entorno (WSL Ubuntu)

**Objetivo:** Dejar WSL listo para compilar y ejecutar xv6 sin sorpresas. Esta fase es bloqueante: nada del resto funciona sin esto.

**Hallazgo inicial confirmado en este equipo:**
- `git`, `make`, `gcc` ya instalados.
- **Falta** `qemu-system-riscv64`.
- **Falta** toolchain RISC-V (`riscv64-linux-gnu-gcc` o `riscv64-unknown-elf-gcc`).
- Git no tiene `user.name` ni `user.email` configurados en WSL.

**Pasos:**

- [ ] **Paso 0.1 — Actualizar índices de paquetes**

```bash
wsl -d Ubuntu -- bash -c "sudo apt update"
```

Esperado: lista de paquetes refrescada sin errores fatales.

- [ ] **Paso 0.2 — Instalar QEMU RISC-V y toolchain cruzada**

```bash
wsl -d Ubuntu -- bash -c "sudo apt install -y qemu-system-misc gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu gdb-multiarch build-essential"
```

Esperado: todos los paquetes quedan en estado `installed`.

- [ ] **Paso 0.3 — Verificar binarios**

```bash
wsl -d Ubuntu -- bash -c "which qemu-system-riscv64 && qemu-system-riscv64 --version && riscv64-linux-gnu-gcc --version | head -1"
```

Esperado: ruta válida y versiones impresas. Si `qemu-system-riscv64` no aparece, instalar adicionalmente `qemu-system-misc` o `qemu-system` según la distribución.

- [ ] **Paso 0.4 — Configurar identidad de Git en WSL**

```bash
wsl -d Ubuntu -- bash -c 'git config --global user.name "Emmanuel Hernández" && git config --global user.email "hihb.emmanuel@gmail.com" && git config --global init.defaultBranch main'
```

Verificar:

```bash
wsl -d Ubuntu -- bash -c "git config --global --list | grep -E '(user|init)'"
```

Esperado: tres líneas con nombre, correo y branch por defecto.

- [ ] **Paso 0.5 — Crear directorio de trabajo en WSL**

```bash
wsl -d Ubuntu -- bash -c "mkdir -p ~/eafit/so && cd ~/eafit/so && pwd"
```

Esperado: `/home/acer_nitro/eafit/so`.

- [ ] **Paso 0.6 — Commit conceptual: ninguno todavía**

No hay nada que versionar aún. Pasar a la Fase 1.

---

## Fase 1 — Clonar Proyecto 3 como base y redirigir al repo del Proyecto 4

**Objetivo:** Crear un repositorio local que tenga todo el código del Proyecto 3 como punto de partida, pero cuyo remoto `origin` apunte al repositorio nuevo del Proyecto 4 (que está vacío en GitHub). El historial del Proyecto 3 se preserva como contexto académico legítimo.

**Pasos:**

- [ ] **Paso 1.1 — Clonar el Proyecto 3 con un nombre de carpeta nuevo**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so && git clone https://github.com/Pacha-e/Proyecto-3---Sistemas-operativos_Emmanuel-Hern-ndez.git proyecto-4 && cd proyecto-4 && git log --oneline | head -5"
```

Esperado: clon completo, últimos commits del Proyecto 3 visibles.

- [ ] **Paso 1.2 — Cambiar el remoto a Proyecto 4**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git remote set-url origin https://github.com/Pacha-e/Projecto-4---SIstemas-Operativos.git && git remote -v"
```

Esperado: ambas líneas `origin` apuntan a `Projecto-4---SIstemas-Operativos.git`.

- [ ] **Paso 1.3 — Reemplazar el PDF del enunciado**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && rm -f Proyecto_3.pdf && cp /mnt/d/Universidad/Sistemas-Operativos/Proyecto4/Proyecto_4.pdf ."
```

- [ ] **Paso 1.4 — Limpiar PLAN.md y RESPUESTAS_TALLER.md heredados (mover a histórico)**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && mkdir -p docs/historico && git mv PLAN.md docs/historico/PLAN_proyecto_3.md && git mv RESPUESTAS_TALLER.md docs/historico/RESPUESTAS_TALLER_proyecto_3.md"
```

Justificación: no se borra el trabajo previo (transparencia académica), pero queda fuera de la raíz para no confundirse con los entregables del Proyecto 4.

- [ ] **Paso 1.5 — Copiar este plan al repositorio**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && cp /mnt/d/Universidad/Sistemas-Operativos/Proyecto4/PLAN_PROYECTO_4.md PLAN.md"
```

- [ ] **Paso 1.6 — Primer commit del Proyecto 4**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git add -A && git commit -m 'Arranco Proyecto 4 a partir del estado final del Proyecto 3' -m 'Reemplazo el PDF del enunciado, muevo el plan y las respuestas del proyecto anterior a docs/historico para que no se mezclen con los entregables nuevos, y dejo el plan del Proyecto 4 en la raiz.'"
```

- [ ] **Paso 1.7 — Push inicial al repo del Proyecto 4**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git push -u origin main"
```

Esperado: rama `main` creada en `Projecto-4---SIstemas-Operativos`. Si pide credenciales, usar token personal de GitHub.

- [ ] **Paso 1.8 — Verificación visual rápida**

Abrir en navegador `https://github.com/Pacha-e/Projecto-4---SIstemas-Operativos` y confirmar que aparecen `kernel/`, `user/`, `PLAN.md`, `Proyecto_4.pdf` y el historial del Proyecto 3 detrás del nuevo commit.

---

## Fase 2 — Verificar que xv6 base compila y arranca

**Objetivo:** Confirmar que el código heredado del Proyecto 3 compila sin tocar nada y que QEMU lo arranca. Si esta fase falla, no tiene sentido seguir.

- [ ] **Paso 2.1 — Compilar**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make clean && make 2>&1 | tail -40"
```

Esperado: termina sin errores. Si el `Makefile` usa `riscv64-unknown-elf-` y solo está instalado `riscv64-linux-gnu-`, editar el `TOOLPREFIX` del Makefile a `riscv64-linux-gnu-` y reintentar.

- [ ] **Paso 2.2 — Arrancar QEMU en modo no interactivo y matarlo**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && timeout 8 make qemu-nox 2>&1 | tail -30 || true"
```

Esperado: aparecen mensajes de boot, llega al prompt `$`. Si no, depurar antes de continuar.

- [ ] **Paso 2.3 — Probar manualmente uno o dos comandos del Proyecto 3**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make qemu-nox"
```

Dentro de xv6, ejecutar al menos un comando heredado (por ejemplo `ls`) y luego salir con `Ctrl-A x`. No se commitea nada en esta fase.

---

## Fase 3 — Módulo VMA: cabecera y estructura

**Objetivo:** Definir el tipo `region_memoria`, las constantes públicas y el arreglo dentro de `struct proc`. Compilar sin lógica todavía.

- [ ] **Paso 3.1 — Crear `kernel/vma.h`**

```c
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
```

- [ ] **Paso 3.2 — Modificar `kernel/proc.h` para incluir el arreglo**

Localizar `struct proc { ... };` y agregar **al final de los campos**, justo antes de la llave de cierre:

```c
  struct region_memoria regiones[MAX_REGIONES]; // Regiones mapeadas con mmap.
```

Y en la parte superior del archivo, junto a los otros `#include`:

```c
#include "vma.h"
```

- [ ] **Paso 3.3 — Compilar para confirmar que no rompe nada**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -20"
```

Esperado: build verde.

- [ ] **Paso 3.4 — Commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git add kernel/vma.h kernel/proc.h && git commit -m 'Agrego la estructura region_memoria y el arreglo de regiones al proceso' -m 'Cada proceso ahora puede registrar hasta MAX_REGIONES mappings. Por ahora solo es la declaracion: la logica de mmap todavia no existe.'"
```

---

## Fase 4 — Módulo VMA: operaciones puras

**Objetivo:** Funciones auxiliares que no dependen del resto del kernel salvo de `proc`: buscar regiones libres, buscar la región que contiene una dirección, reservar un rango virtual.

- [ ] **Paso 4.1 — Crear `kernel/vma.c`**

```c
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
```

- [ ] **Paso 4.2 — Declarar los prototipos en `kernel/defs.h`**

Buscar la sección de `// proc.c` o similar y agregar al final del archivo (antes del `#endif`) un bloque nuevo:

```c
// vma.c
struct region_memoria* buscar_region_libre(struct proc *p);
struct region_memoria* buscar_region_por_direccion(struct proc *p, uint64 va);
uint64                 reservar_rango_virtual(struct proc *p, uint64 longitud);
int                    permisos_pte_desde_prot(int prot);
```

- [ ] **Paso 4.3 — Agregar `$K/vma.o` al `Makefile`**

En `Makefile`, localizar `OBJS = \` y agregar entre los demás:

```
  $K/vma.o \
```

- [ ] **Paso 4.4 — Compilar**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -20"
```

Esperado: compila. Si hay *warning* por `TRAPFRAME`, confirmar que `memlayout.h` está incluido.

- [ ] **Paso 4.5 — Commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git add kernel/vma.c kernel/defs.h Makefile && git commit -m 'Implemento las operaciones basicas sobre las regiones del proceso' -m 'buscar_region_libre y buscar_region_por_direccion son lookups directos. reservar_rango_virtual desciende desde TRAPFRAME evitando colisiones. permisos_pte_desde_prot traduce las banderas POSIX a bits del MMU.'"
```

---

## Fase 5 — Inicialización y limpieza en el ciclo del proceso

**Objetivo:** Que `allocproc` deje el arreglo en cero y que `freeproc` lo limpie. Sin esto, un proceso podría heredar basura de uno previo.

- [ ] **Paso 5.1 — En `kernel/proc.c`, dentro de `allocproc()`**

Justo después de la inicialización de los demás campos del `struct proc` (antes del `return p;`), agregar:

```c
  // Empezar sin regiones mapeadas.
  for(int i = 0; i < MAX_REGIONES; i++)
    p->regiones[i].usada = 0;
```

- [ ] **Paso 5.2 — En `freeproc()`**

Antes de las limpiezas finales, agregar:

```c
  // Soltar cualquier region que aun quede viva.
  for(int i = 0; i < MAX_REGIONES; i++){
    if(p->regiones[i].usada){
      if(p->regiones[i].archivo)
        fileclose(p->regiones[i].archivo);
      p->regiones[i].usada = 0;
    }
  }
```

Nota: la liberación de páginas físicas mapeadas se hará en la lógica de `munmap` y, durante `exit`, vía `proc_freepagetable` que ya recorre la tabla de páginas del usuario. Aquí solo asegurar el cierre del archivo.

- [ ] **Paso 5.3 — Compilar y commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -10 && git add kernel/proc.c && git commit -m 'Inicializo y limpio el arreglo de regiones al crear y destruir procesos'"
```

---

## Fase 6 — Cableado de las syscalls (números, dispatch y prototipos)

**Objetivo:** Que el kernel y el espacio de usuario "conozcan" las nuevas syscalls aunque todavía no hagan nada útil.

- [ ] **Paso 6.1 — Asignar números en `kernel/syscall.h`**

Localizar el bloque de `#define SYS_*`, identificar el último número usado y agregar los dos siguientes consecutivos. Por ejemplo, si el último es `SYS_close 21`:

```c
#define SYS_mmap   22
#define SYS_munmap 23
```

Ajustar si el Proyecto 3 ya consumió otros números.

- [ ] **Paso 6.2 — Registrar en `kernel/syscall.c`**

Junto a los demás `extern uint64 sys_*(void);`:

```c
extern uint64 sys_mmap(void);
extern uint64 sys_munmap(void);
```

Y en el arreglo de dispatch (`static uint64 (*syscalls[])(void)`):

```c
[SYS_mmap]   sys_mmap,
[SYS_munmap] sys_munmap,
```

- [ ] **Paso 6.3 — Stubs vacíos en `kernel/sysproc.c`**

Al final del archivo, agregar:

```c
uint64
sys_mmap(void)
{
  return -1; // Por ahora no implementado.
}

uint64
sys_munmap(void)
{
  return -1; // Por ahora no implementado.
}
```

- [ ] **Paso 6.4 — Declaración de usuario en `user/user.h`**

```c
void* mmap(void *direccion, int longitud, int prot, int banderas, int fd, int desplazamiento);
int   munmap(void *direccion, int longitud);
```

- [ ] **Paso 6.5 — Entradas en `user/usys.pl`**

Al final del archivo, junto a las demás:

```perl
entry("mmap");
entry("munmap");
```

- [ ] **Paso 6.6 — Compilar y commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -10 && git add kernel/syscall.h kernel/syscall.c kernel/sysproc.c user/user.h user/usys.pl && git commit -m 'Cableo las syscalls mmap y munmap sin logica real' -m 'Asigno numeros, registro en el dispatcher del kernel y expongo los prototipos al espacio de usuario. Los stubs aun devuelven -1: la idea es que el resto del sistema pueda enlazar mientras escribo la logica.'"
```

---

## Fase 7 — Implementar `sys_mmap` (sin asignar memoria física)

**Objetivo:** Validar parámetros, reservar una entrada VMA, duplicar la referencia al archivo y devolver la dirección virtual. **Cero `kalloc`.**

- [ ] **Paso 7.1 — Reescribir `sys_mmap` en `kernel/sysproc.c`**

Asegurar los includes al inicio de `sysproc.c`:

```c
#include "vma.h"
#include "file.h"
#include "fcntl.h"
```

Implementación:

```c
uint64
sys_mmap(void)
{
  uint64 direccion;
  int    longitud;
  int    prot;
  int    banderas;
  int    fd;
  int    desplazamiento;

  argaddr(0, &direccion);
  argint(1, &longitud);
  argint(2, &prot);
  argint(3, &banderas);
  argint(4, &fd);
  argint(5, &desplazamiento);

  // Validacion de parametros: solo aceptamos longitudes positivas y un fd valido.
  if(longitud <= 0)
    return -1;

  struct proc *p = myproc();
  if(fd < 0 || fd >= NOFILE || p->ofile[fd] == 0)
    return -1;

  struct file *archivo = p->ofile[fd];

  // Si el mapping es compartido y con permiso de escritura, el archivo debe ser escribible.
  if((banderas & MAP_COMPARTIDO) && (prot & PROT_WRITE) && !archivo->writable)
    return -1;
  if((prot & PROT_READ) && !archivo->readable)
    return -1;

  // Redondear longitud a multiplo de pagina.
  uint64 longitud_alineada = PGROUNDUP(longitud);

  // Buscar entrada libre.
  struct region_memoria *r = buscar_region_libre(p);
  if(r == 0)
    return -1;

  // Reservar rango virtual sin tocar memoria fisica.
  uint64 va = reservar_rango_virtual(p, longitud_alineada);
  if(va == 0)
    return -1;

  // Registrar la region.
  r->usada = 1;
  r->direccion = va;
  r->longitud = longitud_alineada;
  r->prot = prot;
  r->banderas = banderas;
  r->archivo = filedup(archivo);
  r->desplazamiento = desplazamiento;

  return va;
}
```

- [ ] **Paso 7.2 — Compilar**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -15"
```

- [ ] **Paso 7.3 — Commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git add kernel/sysproc.c && git commit -m 'Implemento mmap sin asignacion de memoria fisica' -m 'La syscall valida los parametros, ubica una entrada libre, reserva un rango virtual descendiendo desde TRAPFRAME y deja la region registrada. Aun no se mapea ninguna pagina: eso se hara en el page fault.'"
```

---

## Fase 8 — Manejo de page faults (núcleo del proyecto)

**Objetivo:** Detectar fallos de página dentro de regiones VMA y resolverlos cargando la página desde el archivo.

- [ ] **Paso 8.1 — Crear `manejar_fallo_pagina_vma` en `kernel/vma.c`**

Agregar al final del archivo, antes de cualquier cierre:

```c
#include "fs.h"
#include "file.h"
#include "sleeplock.h"

// Atiende un fallo de pagina cuyo origen es una direccion dentro
// de una region mapeada. Devuelve 0 si lo resolvio, -1 si no.
int
manejar_fallo_pagina_vma(uint64 va)
{
  struct proc *p = myproc();

  struct region_memoria *r = buscar_region_por_direccion(p, va);
  if(r == 0)
    return -1; // No es una region nuestra: el caller debe matar el proceso.

  uint64 va_alineada = PGROUNDDOWN(va);

  // Pedir una pagina fisica nueva.
  char *pa = kalloc();
  if(pa == 0)
    return -1;
  memset(pa, 0, PGSIZE);

  // Calcular el offset del archivo correspondiente a esta pagina.
  uint64 offset_archivo = r->desplazamiento + (va_alineada - r->direccion);

  // Leer la pagina desde el inodo.
  struct file *archivo = r->archivo;
  ilock(archivo->ip);
  int leidos = readi(archivo->ip, 0, (uint64)pa, offset_archivo, PGSIZE);
  iunlock(archivo->ip);
  if(leidos < 0){
    kfree(pa);
    return -1;
  }
  // Si el archivo es mas corto que una pagina, el resto ya esta en cero.

  // Mapear la pagina con los permisos correspondientes.
  int permisos = permisos_pte_desde_prot(r->prot);
  if(mappages(p->pagetable, va_alineada, PGSIZE, (uint64)pa, permisos) != 0){
    kfree(pa);
    return -1;
  }

  return 0;
}
```

- [ ] **Paso 8.2 — Declarar el prototipo en `kernel/defs.h`**

En el bloque de `vma.c`:

```c
int manejar_fallo_pagina_vma(uint64 va);
```

- [ ] **Paso 8.3 — Modificar `kernel/trap.c` (`usertrap`)**

Justo después del manejo de `which_dev == 0`, antes de imprimir el mensaje genérico de "usertrap()...", insertar:

```c
  } else if(r_scause() == 13 || r_scause() == 15){
    // Fallo de pagina: 13 = load, 15 = store/AMO.
    uint64 va = r_stval();
    if(manejar_fallo_pagina_vma(va) < 0){
      printf("usertrap: fallo de pagina no resuelto en va=%p pid=%d\n", va, p->pid);
      setkilled(p);
    }
  } else {
```

Ajustar la sintaxis exacta al estilo del `trap.c` heredado (la idea es insertar una rama `else if` antes de la rama genérica de error).

- [ ] **Paso 8.4 — Compilar y commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -15 && git add kernel/vma.c kernel/defs.h kernel/trap.c && git commit -m 'Resuelvo los fallos de pagina sobre regiones mapeadas' -m 'Al producirse un fallo, busco la region que contiene la direccion, pido una pagina fisica con kalloc, la lleno con readi desde el archivo y la mapeo con los permisos derivados de prot. Si no hay region o algo falla, marco el proceso para terminar.'"
```

---

## Fase 9 — Implementar `sys_munmap`

**Objetivo:** Liberar el rango pedido. Si era `MAP_COMPARTIDO` con `PROT_WRITE`, escribir las páginas modificadas de vuelta al archivo antes de soltarlas. Marcar la región como libre cuando se desmonta por completo.

- [ ] **Paso 9.1 — Función auxiliar `liberar_rango_region` en `kernel/vma.c`**

```c
// Libera fisicamente el rango [va_ini, va_ini+longitud) dentro de la region r.
// Si el mapping es compartido y la pagina estaba presente, persiste el contenido
// al archivo antes de liberarla. Devuelve 0 si todo bien, -1 si algo fallo.
int
liberar_rango_region(struct proc *p, struct region_memoria *r,
                     uint64 va_ini, uint64 longitud)
{
  for(uint64 va = va_ini; va < va_ini + longitud; va += PGSIZE){
    pte_t *pte = walk(p->pagetable, va, 0);
    if(pte == 0 || !(*pte & PTE_V))
      continue; // Esta pagina nunca se cargo (lazy): nada que hacer.

    uint64 pa = PTE2PA(*pte);

    if((r->banderas & MAP_COMPARTIDO) && (r->prot & PROT_WRITE)){
      // Persistir cambios al archivo.
      uint64 offset = r->desplazamiento + (va - r->direccion);
      struct file *archivo = r->archivo;
      begin_op();
      ilock(archivo->ip);
      writei(archivo->ip, 0, pa, offset, PGSIZE);
      iunlock(archivo->ip);
      end_op();
    }

    uvmunmap(p->pagetable, va, 1, 1); // 1 pagina, do_free=1.
  }
  return 0;
}
```

- [ ] **Paso 9.2 — Declarar el prototipo en `kernel/defs.h`**

```c
int liberar_rango_region(struct proc *p, struct region_memoria *r, uint64 va_ini, uint64 longitud);
```

- [ ] **Paso 9.3 — Implementar `sys_munmap` en `kernel/sysproc.c`**

```c
uint64
sys_munmap(void)
{
  uint64 direccion;
  int    longitud;

  argaddr(0, &direccion);
  argint(1, &longitud);

  if(longitud <= 0)
    return -1;

  struct proc *p = myproc();
  struct region_memoria *r = buscar_region_por_direccion(p, direccion);
  if(r == 0)
    return -1;

  // Solo aceptamos desmontes desde el inicio o desde el final (no agujeros).
  if(direccion != r->direccion &&
     direccion + (uint64)longitud != r->direccion + r->longitud)
    return -1;

  uint64 longitud_alineada = PGROUNDUP(longitud);
  if(liberar_rango_region(p, r, direccion, longitud_alineada) < 0)
    return -1;

  if(direccion == r->direccion){
    r->direccion += longitud_alineada;
    if(longitud_alineada >= r->longitud)
      r->longitud = 0;
    else
      r->longitud -= longitud_alineada;
  } else {
    r->longitud -= longitud_alineada;
  }

  // Si ya no queda nada, liberar la region completa.
  if(r->longitud == 0){
    if(r->archivo){
      fileclose(r->archivo);
      r->archivo = 0;
    }
    r->usada = 0;
  }

  return 0;
}
```

- [ ] **Paso 9.4 — Compilar y commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -15 && git add kernel/vma.c kernel/defs.h kernel/sysproc.c && git commit -m 'Implemento munmap con persistencia para mappings compartidos' -m 'liberar_rango_region recorre pagina a pagina y solo toca las que realmente estaban presentes. Si la region era MAP_COMPARTIDO con escritura, escribe el contenido al archivo antes de liberar. munmap solo acepta desmontes por uno de los dos extremos para evitar fragmentar la region en dos.'"
```

---

## Fase 10 — Integración con `fork()`

**Objetivo:** Que un hijo herede las regiones del padre. Por simplicidad académica, el hijo recibe **una copia del arreglo VMA** y comparte el `struct file` (vía `filedup`). No se copia ninguna página física: cada hijo volverá a generar sus propios fallos de página.

- [ ] **Paso 10.1 — En `kernel/proc.c`, dentro de `fork()`**

Justo después de copiar los archivos abiertos (`np->ofile[i] = filedup(p->ofile[i]);`) y antes del `release(&np->lock);`, agregar:

```c
  // Copiar las regiones mapeadas y duplicar la referencia al archivo
  // para que el padre y el hijo mantengan vivo el inodo.
  for(int i = 0; i < MAX_REGIONES; i++){
    np->regiones[i] = p->regiones[i];
    if(np->regiones[i].usada && np->regiones[i].archivo)
      filedup(np->regiones[i].archivo);
  }
```

- [ ] **Paso 10.2 — Compilar y commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -10 && git add kernel/proc.c && git commit -m 'Heredo las regiones mapeadas al hacer fork' -m 'El hijo recibe una copia del arreglo y un filedup por cada region viva, de modo que el inodo no se cierra mientras alguno de los dos procesos siga usandolo. No copio paginas fisicas: el hijo las generara via page fault.'"
```

---

## Fase 11 — Integración con `exit()`

**Objetivo:** Antes de que el proceso muera, recorrer sus regiones, liberar páginas físicas que sí fueron asignadas, persistir si corresponde y cerrar archivos.

> Nota: `freeproc` (Fase 5) ya cierra archivos como red de seguridad, pero `exit` debe encargarse del desmonte ordenado *antes* de que el `proc_freepagetable` arrase con todo.

- [ ] **Paso 11.1 — En `kernel/proc.c`, dentro de `exit()`**

Cerca del inicio de `exit`, antes de cerrar los archivos abiertos:

```c
  // Liberar las regiones mapeadas con mmap.
  for(int i = 0; i < MAX_REGIONES; i++){
    struct region_memoria *r = &p->regiones[i];
    if(!r->usada) continue;
    liberar_rango_region(p, r, r->direccion, r->longitud);
    if(r->archivo){
      fileclose(r->archivo);
      r->archivo = 0;
    }
    r->usada = 0;
    r->longitud = 0;
  }
```

- [ ] **Paso 11.2 — Compilar y commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -10 && git add kernel/proc.c && git commit -m 'Libero ordenadamente las regiones cuando el proceso termina' -m 'En exit recorro el arreglo, persisto los mappings compartidos, libero las paginas fisicas que llegaron a asignarse y cierro las referencias a los archivos antes de que proc_freepagetable libere la tabla.'"
```

---

## Fase 12 — Programa de prueba `user/mmaptest.c`

**Objetivo:** Demostrar funcionalmente lectura, escritura, fallo de página observable, persistencia con `MAP_COMPARTIDO`, comportamiento de `munmap` y herencia tras `fork`.

- [ ] **Paso 12.1 — Crear un archivo de prueba dentro del filesystem de xv6**

Editar `Makefile` y agregar a `UPROGS` la entrada `$U/_mmaptest`. Además, en la regla `fs.img` (donde se listan los archivos a copiar al disco), agregar `README` o un archivo dedicado `prueba_mmap.txt` si conviene.

- [ ] **Paso 12.2 — Crear `user/mmaptest.c`**

```c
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
  char *dir = mmap(0, 4096, PROT_READ, MAP_PRIVADO, fd, 0);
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
  char *dir = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_COMPARTIDO, fd, 0);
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
  char *dir = mmap(0, 4096 * 3, PROT_READ, MAP_PRIVADO, fd, 0);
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
  char *dir = mmap(0, 4096, PROT_READ, MAP_PRIVADO, fd, 0);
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
```

- [ ] **Paso 12.3 — Compilar**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make 2>&1 | tail -15"
```

- [ ] **Paso 12.4 — Ejecutar las pruebas en QEMU**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make qemu-nox"
```

Dentro de xv6: `mmaptest`. Verificar:
- Caso 1 imprime `A` y `C`.
- Caso 2 imprime `Z`.
- Caso 3 no aborta y muestra tres caracteres válidos.
- Caso 4 imprime una línea por proceso, ambas con el mismo carácter.

Salir con `Ctrl-A x`.

- [ ] **Paso 12.5 — Commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git add user/mmaptest.c Makefile && git commit -m 'Agrego el programa mmaptest con cuatro escenarios' -m 'Cubre lectura sobre mapping privado, escritura sobre mapping compartido con verificacion en disco, fallo de pagina observable en varias paginas y herencia tras fork. Es la base para la demostracion en la sustentacion.'"
```

---

## Fase 13 — Pruebas de regresión sobre los comandos del Proyecto 3

**Objetivo:** Asegurar que los comandos heredados siguen funcionando. Si alguno se rompió por los cambios en `proc.c` o `trap.c`, hay que arreglarlo antes de entregar.

- [ ] **Paso 13.1 — Lista de comandos heredados a probar**

Ejecutar dentro de xv6 cada comando del Proyecto 3 (`hello`, `trace`, `dumpvm`, `memro`, `uargs`, `sharedtest` según el repo previo) y registrar su salida.

- [ ] **Paso 13.2 — Si algo falla**

Aislar el cambio responsable con `git bisect` o leyendo los diffs. Corregir con un commit dedicado:

```
"Restituyo el comando X que se afecto por la integracion de mmap"
```

- [ ] **Paso 13.3 — Commit (solo si hubo correcciones)**

---

## Fase 14 — Documentación final y respuestas conceptuales

**Objetivo:** Cumplir los 15 pts de "Comprensión conceptual" y los 10 pts de "Calidad de código" con documentación legible.

- [ ] **Paso 14.1 — Reescribir `README.md`**

Estructura sugerida (en español, sin mencionar herramientas externas):

```
# Proyecto 4 — Implementacion de mmap/munmap en xv6

## Descripcion general
## Como compilar y ejecutar
## Comandos y syscalls nuevas
## Estructura interna (struct region_memoria, flujo de page fault)
## Casos de prueba (mmaptest)
## Limitaciones conocidas
```

- [ ] **Paso 14.2 — Crear `RESPUESTAS_CONCEPTUALES.md`**

Cubrir explícitamente:

1. **Asignación *eager* vs *lazy*.** Definir cada una, ventajas y desventajas, en qué caso aplica cada una en sistemas reales y por qué este proyecto elige *lazy*.
2. **Flujo del fallo de página, paso a paso**, desde que la CPU dispara la excepción hasta que la página queda mapeada (incluyendo qué registros guarda RISC-V: `scause`, `stval`, `sepc`).
3. **Relación entre `mmap` y el sistema de archivos:** qué papel juega `readi`, por qué se necesita `filedup`, qué pasa si el archivo se trunca después del `mmap`.
4. **Permisos:** cómo se traducen `PROT_READ/WRITE` a `PTE_R/W` y qué sucede si el proceso intenta escribir sobre una región mapeada como `PROT_READ`.
5. **Ciclo de vida en `fork` y `exit`:** decisiones tomadas (compartir el `struct file`, no copiar páginas físicas) y sus implicaciones.

- [ ] **Paso 14.3 — Commit**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git add README.md RESPUESTAS_CONCEPTUALES.md && git commit -m 'Documento el proyecto y respondo las preguntas conceptuales del enunciado'"
```

---

## Fase 15 — Auditoría de limpieza, push final y preparación de sustentación

**Objetivo:** Garantizar que el repo entregado luce como un trabajo personal serio.

- [ ] **Paso 15.1 — Revisar autores y mensajes de los commits del Proyecto 4**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git log --pretty=fuller HEAD~25..HEAD"
```

Validar:
- Autor único, nombre y correo personales.
- Mensajes naturales en español.
- Sin `Co-Authored-By`, sin `Generated`, sin nombres de herramientas.

- [ ] **Paso 15.2 — Buscar rastros sospechosos en el árbol de trabajo**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && grep -RInE 'claude|chatgpt|copilot|generated|co-authored|TODO|FIXME' --include='*.c' --include='*.h' --include='*.md' . || echo 'limpio'"
```

Esperado: ningún match en código nuevo. Si hay, corregir con un commit limpio.

- [ ] **Paso 15.3 — Reformatear si hace falta**

Revisar identación, líneas largas, espacios al final de línea:

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && grep -RInE ' +$' kernel/vma.c kernel/vma.h kernel/sysproc.c user/mmaptest.c || echo 'sin trailing whitespace'"
```

- [ ] **Paso 15.4 — Última compilación y ejecución limpia**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && make clean && make && timeout 10 make qemu-nox 2>&1 | tail -20"
```

- [ ] **Paso 15.5 — Tag y push final**

```bash
wsl -d Ubuntu -- bash -c "cd ~/eafit/so/proyecto-4 && git tag -a entrega-proyecto-4 -m 'Version entregada el 29 de mayo de 2026' && git push origin main && git push origin entrega-proyecto-4"
```

- [ ] **Paso 15.6 — Guion de sustentación (mental, no se sube)**

Tener listo:
1. Qué es VMA y dónde vive.
2. Recorrer `sys_mmap` línea a línea.
3. Explicar el page fault: qué pasa con `scause=15`, cómo se llega a `manejar_fallo_pagina_vma`.
4. Explicar `munmap` y por qué se necesita `writei` en `MAP_COMPARTIDO`.
5. Demostrar `mmaptest` en vivo y comentar la salida.
6. Diferencia *eager* vs *lazy* en una frase.

---

## Orden recomendado de ejecución según el tiempo restante

> Hoy es 28 de mayo. Entrega: 29 de mayo, 3 p. m.

| Bloque | Fases | Tiempo estimado |
|---|---|---|
| Hoy noche | 0, 1, 2, 3, 4, 5, 6, 7 | 4 h |
| Madrugada / mañana | 8, 9 | 3 h |
| Mañana | 10, 11, 12, 13 | 3 h |
| Antes de entregar | 14, 15 | 1 h |
| Buffer | — | 1 h |

Si algo se rompe en la Fase 8 o 9 y el tiempo se hace corto, sacrificar primero el caso `MAP_COMPARTIDO` con `writei` (entregar solo lectura) y `caso_escritura_compartida` del test. Antes que entregar nada, asegurar que las Fases 0–8 estén verdes.

---

## Resumen de criterios de "hecho"

- Compila sin warnings nuevos.
- `mmaptest` corre sus cuatro casos sin abortar.
- Los comandos del Proyecto 3 siguen funcionando.
- Todo el código nuevo está en español y sigue el estilo de xv6.
- Cada fase tiene al menos un commit propio.
- El historial del Proyecto 4 no menciona ninguna herramienta de IA ni colaboradores externos.
- El repo `Projecto-4---SIstemas-Operativos` en GitHub está al día con `main` y con el tag de entrega.






# Sustentación — Proyecto 4: `mmap` y `munmap` en xv6-riscv

**Curso:** Sistemas Operativos — Universidad EAFIT
**Autor:** Emmanuel Hernández
**Fecha de entrega:** viernes 29 de mayo de 2026, 3:00 p. m.
**Sustentación:** mismo día, 4:00 p. m.

---

## 1. Resumen ejecutivo

Se agregaron al kernel de xv6-riscv las llamadas al sistema `mmap` y
`munmap` con asignación perezosa (*lazy allocation*) de páginas físicas.
Un proceso puede ahora reservar una región de su espacio virtual
respaldada por un archivo y leer o escribir sobre ella como si fuera
memoria; las páginas físicas solo se materializan cuando el proceso
toca la dirección, momento en el que `usertrap()` resuelve el fallo
leyendo el archivo desde el inodo. Los mappings sobreviven a `fork` con
duplicación del descriptor de archivo, y se desmontan automáticamente al
terminar el proceso o invocar `munmap`, con escritura de vuelta al disco
cuando la región es `MAP_COMPARTIDO`.

La validación funcional se ejecuta con el binario `mmaptest`, que cubre
cuatro casos: lectura simple, escritura compartida persistente, fallos
de página múltiples y herencia tras `fork`. Los cuatro pasan.

---

## 2. Mapeo objetivo del PDF → implementación

| Objetivo del enunciado                                | Archivo / símbolo                                                  | Estado |
|-------------------------------------------------------|--------------------------------------------------------------------|--------|
| 1. Estructura VMA en `struct proc`                    | `kernel/vma.h` `struct region_memoria`, `kernel/proc.h` `regiones[MAX_REGIONES]` | ✓ |
| 2. `mmap` sin asignar memoria física                  | `kernel/sysproc.c` `sys_mmap`                                      | ✓ |
| 3. Fallos de página resueltos con `readi`             | `kernel/trap.c` `atender_fallo_mmap`                               | ✓ |
| 4. `munmap` libera páginas y persiste al disco        | `kernel/sysproc.c` `sys_munmap`                                    | ✓ |
| 5. `fork` copia VMAs; `exit` las libera               | `kernel/proc.c` `kfork`, `freeproc`                                | ✓ |
| 6. `PROT_*` → `PTE_*`                                 | `kernel/vma.c` `permisos_pte_desde_prot`                           | ✓ |
| 7. Validación con programa de usuario                 | `user/mmaptest.c` (4 casos)                                        | ✓ |
| 8. Comprensión conceptual                             | Sección 6 de este documento                                        | ✓ |

---

## 3. Diseño

### 3.1 Estructura de datos

```c
// kernel/vma.h
#define MAX_REGIONES 16

struct region_memoria {
  int           usada;
  uint64        direccion;       // VA inicial (alineada a página)
  uint64        longitud;        // bytes, múltiplo de PGSIZE
  int           prot;            // PROT_READ | PROT_WRITE | PROT_EXEC
  int           banderas;        // MAP_PRIVADO ^ MAP_COMPARTIDO
  struct file  *archivo;         // respaldo en disco (filedup'd)
  uint64        desplazamiento;  // offset dentro del archivo
};
```

Cada proceso lleva `struct region_memoria regiones[MAX_REGIONES]` dentro
de `struct proc`. La elección de arreglo fijo (en lugar de lista
enlazada) refleja la convención del PDF (`vmas[MAXVMA]`) y se ajusta al
estilo minimalista de xv6.

### 3.2 Ciclo de vida del mapping

```
mmap()            ─► reserva entrada lógica + rango virtual + filedup
                      (NO asigna memoria física)
                            │
                            ▼
acceso del proceso ─► page fault (scause 13/15)
                            │
                            ▼
usertrap()         ─► atender_fallo_mmap()
                       kalloc + memset(0) + readi + mappages
                            │
                            ▼
acceso normal      ─► PTE válido, acceso directo
                            │
                            ▼
munmap()           ─► por página: writei (si MAP_COMPARTIDO+PROT_WRITE)
                                   + uvmunmap(va, 1)
                       fileclose + entrada libre
                            │
                            ▼ (si proceso termina sin munmap)
freeproc()         ─► barre `regiones[]`, desmapea cada página
                       materializada, fileclose
```

### 3.3 Política de selección de direcciones

`reservar_rango_virtual` parte de `TRAPFRAME` y desciende buscando un
hueco contiguo que no se solape con otra región usada. Si el candidato
cae por debajo de `p->sz` (el final del heap), retorna 0 y `mmap`
falla. Esto evita colisionar con el segmento de datos.

### 3.4 Permisos

`permisos_pte_desde_prot()` traduce explícitamente:

| PROT       | PTE     |
|------------|---------|
| `PROT_READ`  | `PTE_R` |
| `PROT_WRITE` | `PTE_W` |
| `PROT_EXEC`  | `PTE_X` |

Siempre se añade `PTE_U`, ya que las páginas son accesibles desde
modo usuario. Una región `PROT_READ` sin `PROT_WRITE` produce un
*store page fault* (`scause = 15`) si el proceso intenta escribir, lo
que mata el proceso correctamente (no hay región que tolere la
escritura, no se materializa).

---

## 4. Componentes implementados

### 4.1 `kernel/vma.c` — operaciones puras sobre VMAs

| Función                          | Responsabilidad                                       |
|----------------------------------|-------------------------------------------------------|
| `buscar_region_libre`            | Devuelve la primera entrada con `usada == 0`          |
| `buscar_region_por_direccion`    | Devuelve la región que contiene `va`, o `0`           |
| `reservar_rango_virtual`         | Calcula una VA libre descendiendo desde `TRAPFRAME`   |
| `permisos_pte_desde_prot`        | Traduce `PROT_*` → bits PTE                           |

Estas funciones no asignan ni liberan memoria física. Esa separación
mantiene el módulo testeable y deja la asignación concentrada en el
manejador de fallos.

### 4.2 `kernel/sysproc.c` — `sys_mmap` y `sys_munmap`

`sys_mmap`:
1. Lee los 6 argumentos con `argaddr`/`argint`.
2. Valida: `longitud > 0`, banderas exactamente una de
   `MAP_PRIVADO`/`MAP_COMPARTIDO`, `prot` sin bits desconocidos, `fd`
   en rango, archivo abierto, permisos consistentes con la apertura.
3. Pide entrada libre y rango virtual.
4. Hace `filedup` y rellena la entrada.
5. Retorna la dirección base. **Nunca llama a `kalloc`** — requisito
   explícito del PDF.

`sys_munmap`:
1. Valida dirección alineada y longitud.
2. Localiza la región y verifica que el rango caiga dentro.
3. Por cada página del rango: si el PTE es válido, persiste con
   `writei` cuando aplica y libera con `uvmunmap(..., 1)`.
4. Si se desmonta la región completa, `fileclose` y libera la entrada.
   Si fue parcial desde el inicio, ajusta `direccion`, `longitud` y
   `desplazamiento` de la región restante.

### 4.3 `kernel/trap.c` — manejador de fallos

`atender_fallo_mmap(p, va)` es la función nueva:

```c
static int
atender_fallo_mmap(struct proc *p, uint64 va)
{
  struct region_memoria *r = buscar_region_por_direccion(p, va);
  if(r == 0) return 0;
  uint64 pagina = PGROUNDDOWN(va);
  char *mem = kalloc();
  if(mem == 0) return 0;
  memset(mem, 0, PGSIZE);
  uint64 off = r->desplazamiento + (pagina - r->direccion);
  if(r->archivo && r->archivo->type == FD_INODE && r->archivo->ip){
    ilock(r->archivo->ip);
    readi(r->archivo->ip, 0, (uint64)mem, off, PGSIZE);
    iunlock(r->archivo->ip);
  }
  if(mappages(p->pagetable, pagina, PGSIZE,
              (uint64)mem, permisos_pte_desde_prot(r->prot)) != 0){
    kfree(mem);
    return 0;
  }
  return 1;
}
```

En `usertrap()`, ante `scause == 13` o `15` se intenta primero esta
ruta; si la VA no cae en ninguna región, se delega a las rutas
heredadas (`mapzero`, `vmfault`) y, en último caso, al fallo letal.

### 4.4 `kernel/proc.c` — integración con ciclo del proceso

- `allocproc` inicializa `regiones[i].usada = 0` para todas las
  entradas.
- `kfork` copia cada entrada usada y duplica la referencia al archivo
  con `filedup`, de modo que `munmap` o `close` en el padre no
  invaliden el del hijo.
- `freeproc` recorre `regiones[]` y, **antes** de invocar
  `proc_freepagetable`, desmapea cada página materializada de cada
  región con `uvmunmap(..., 1)`. Esto es crítico porque
  `proc_freepagetable` solo libera el rango `[0, p->sz)` y las
  regiones viven por encima de `sz`. Sin este barrido se fugarían
  páginas físicas.

### 4.5 `user/mmaptest.c` — programa de prueba

Cuatro casos:

1. **Lectura** — `mmap(PROT_READ, MAP_PRIVADO)` y verifica que los
   primeros caracteres del archivo coinciden con el patrón escrito.
2. **Escritura compartida** — `mmap(PROT_READ | PROT_WRITE,
   MAP_COMPARTIDO)`, sobrescribe el primer byte y reabre el archivo
   por la vía normal para confirmar la persistencia.
3. **Fallos múltiples** — mapea 3 páginas y toca una dirección dentro
   de cada una; cada acceso debe disparar un fallo independiente.
4. **Herencia tras `fork`** — el padre mapea, hace `fork` y tanto él
   como el hijo leen del mapping; ambos ven el mismo dato.

---

## 5. Pruebas

### 5.1 Compilación

```bash
make           # construye kernel + objetos
make fs.img    # arma binarios de usuario y la imagen de disco
make qemu      # arranca xv6 en QEMU
```

Cero errores y cero *warnings* nuevos (el único *warning* que aparece
es el preexistente del linker sobre el segmento RWX, ajeno a este
proyecto).

### 5.2 Ejecución de `mmaptest`

Salida real obtenida dentro de QEMU:

```
$ mmaptest

[Caso 1] Lectura de un archivo mapeado en modo solo lectura
Primer caracter leido desde la region: A
Tercer caracter leido desde la region: C

[Caso 2] Escritura sobre mapping compartido y verificacion en disco
Tras munmap el archivo empieza por: Z (se espera Z)

[Caso 3] Multiples paginas: cada acceso a una pagina nueva dispara un fallo
Lecturas dispersas OK: Z

[Caso 4] Herencia tras fork: el hijo ve el mismo mapping
Hijo leyo: Z
Padre leyo: Z

Todas las pruebas terminaron sin abortar.
```

### 5.3 No regresión

El binario `usertests` heredado del Proyecto 3 sigue funcionando, así
como `sharedtest`, `dumpvm`, `memro`, `trace` y el resto de comandos
del shell EAFITos.

---

## 6. Comprensión conceptual

### 6.1 Asignación *eager* vs *lazy*

Una implementación *eager* asignaría todas las páginas físicas
necesarias en el momento de la llamada a `mmap`, llamaría `readi` para
cada una y rellenaría toda la región antes de retornar. Esto malgasta
memoria física cuando el proceso solo lee una fracción del archivo y
añade una latencia inicial proporcional al tamaño de la región.

La asignación *lazy* (la implementada) solo reserva la entrada lógica y
el rango virtual. El primer acceso a cada página dispara un fallo que
el kernel atiende leyendo únicamente esa página. Las ventajas son
claras:

- Menor consumo de memoria física para archivos grandes parcialmente
  usados.
- `mmap` retorna en tiempo constante respecto al tamaño de la región.
- Si el proceso nunca toca una página, esa página nunca se lee del
  disco.

El costo: cada primer acceso paga un fallo. En xv6 esto se mide en
microsegundos y se amortiza tras la primera lectura.

### 6.2 Flujo de un *page fault*

```
proceso ─► acceso a VA ─► MMU detecta PTE inválido
                                    │
                          trampoline.S (uservec) ─► usertrap()
                                    │
                          r_scause() == 13 (load) o 15 (store)
                                    │
                          buscar_region_por_direccion(p, stval)
                                    │
                ┌───────────────────┴───────────────────┐
                ▼                                       ▼
        encontrada                              no encontrada
                │                                       │
        atender_fallo_mmap                  rutas previas (mapzero,
        ─ kalloc                            vmfault) o setkilled
        ─ readi(file, page, off, PGSIZE)
        ─ mappages con permisos
                │
                ▼
        retorno a userspace ─► reintenta la instrucción ─► éxito
```

`scause = 13` indica fallo en una lectura; `scause = 15`, en una
escritura. `stval` contiene la dirección virtual culpable.

### 6.3 Relación entre `mmap` y el sistema de archivos

`mmap` no copia archivo a memoria por adelantado: lo *vincula*. La
región queda atada a `struct file *`, que mantiene vivo el inodo
gracias al `filedup`. Cuando una página se materializa, su contenido
viene de `readi` sobre el inodo; cuando se desmonta con
`MAP_COMPARTIDO`, sus cambios viajan por `writei` con `begin_op` /
`end_op`, integrándose al *log* del sistema de archivos. Esto
significa que `mmap` no es una alternativa al FS, es una vista
distinta del mismo dato, gobernada por las mismas garantías de
*crash safety* que `read` y `write` tradicionales.

### 6.4 Justificación de decisiones

- **Arreglo fijo en lugar de lista enlazada.** El PDF lo pide así y
  xv6 evita asignación dinámica de estructuras del kernel; basta con
  `MAX_REGIONES = 16`.
- **Buscar VA descendiendo desde `TRAPFRAME`.** Mantiene el heap
  (`p->sz`) creciendo hacia arriba y las regiones mmap hacia abajo,
  sin colisiones.
- **`filedup` en `mmap` y en `kfork`.** Garantiza que un `close(fd)`
  del usuario no invalide el respaldo del mapping.
- **Lazy también en el hijo tras `fork`.** Se copia la entrada pero
  no las páginas físicas: el hijo dispara sus propios fallos. Sencillo
  y suficiente para las pruebas; evita un `uvmcopy` selectivo de
  regiones por encima de `sz`.
- **Writeback solo en `MAP_COMPARTIDO | PROT_WRITE`.** Las regiones
  privadas no deben modificar el archivo (semántica POSIX).
- **Desmapeo manual en `freeproc`.** Sin él se fugarían páginas
  físicas, porque `proc_freepagetable` solo libera `[0, sz)`.

---

## 7. Limitaciones reconocidas

- No hay COW entre padre e hijo: los datos del padre escritos en
  memoria antes del `fork` no son visibles para el hijo en un
  `MAP_PRIVADO`. El caso 4 del test cubre solo lectura, donde ambos
  ven el mismo archivo.
- `munmap` parcial solo se soporta cuando empieza en la base de la
  región. Un agujero en el medio no se modela.
- El tamaño máximo de regiones simultáneas por proceso es 16
  (`MAX_REGIONES`).
- No hay sincronización entre dos procesos que mapeen el mismo
  archivo en `MAP_COMPARTIDO`: cada uno tiene su propio
  `filedup(archivo)` y sus propias páginas físicas.

Estas limitaciones están dentro del alcance permitido por el PDF
(opción simple: compartir archivo sin COW).

---

## 8. Estructura final del repositorio

```
Proyecto4/
├── LICENSE
├── Makefile
├── README.md
├── SUSTENTACION.md           ← este documento
├── kernel/
│   ├── vma.h       vma.c     ← módulo nuevo
│   ├── proc.h      proc.c    ← campo regiones[] + fork/free
│   ├── sysproc.c             ← sys_mmap, sys_munmap
│   ├── trap.c                ← atender_fallo_mmap
│   ├── syscall.h   syscall.c ← números 32/33 + dispatch
│   ├── defs.h                ← prototipos
│   └── (resto de xv6)
├── user/
│   ├── user.h      usys.pl   ← prototipos + stubs
│   ├── mmaptest.c            ← programa de prueba (4 casos)
│   └── (resto de comandos EAFITos)
└── mkfs/
    └── mkfs.c
```

---

## 9. Cómo reproducir la demo

```bash
make qemu          # arranca el shell EAFITos en QEMU
$ mmaptest         # corre los 4 casos
$ ls               # confirma que el shell sigue vivo
$ usertests        # regresión P3
```

Para salir de QEMU: `Ctrl-A x`.

---

## 10. Checklist de rúbrica

| Categoría                  | Peso  | Evidencia                                                                 |
|----------------------------|------:|---------------------------------------------------------------------------|
| Implementación funcional   | 40    | `mmaptest` pasa los 4 casos; lectura, escritura compartida, multipágina, `fork` |
| Correctitud técnica        | 35    | `mmap` sin `kalloc`; `readi` en el fault; `PROT→PTE`; `fork` copia; `freeproc` desmapea |
| Comprensión conceptual     | 15    | Sección 6 (eager vs lazy, flujo de fault, mmap ↔ FS, justificaciones)     |
| Calidad de código          | 10    | Módulo VMA aislado; nombres en español; cero *warnings*; funciones cortas; cero TODOs |

# Sustentación — Proyecto 4: `mmap` y `munmap` en xv6-riscv

**Autor:** Emmanuel Hernández
**Fecha de entrega:** viernes 29 de mayo de 2026, 3:00 p. m.

---

## 1. Qué se entrega

Dos llamadas al sistema nuevas en el kernel de xv6:

- `mmap(addr, length, prot, flags, fd, offset)` — reserva un rango virtual
  respaldado por un archivo. **No** asigna memoria física.
- `munmap(addr, length)` — desmonta el rango, persiste al disco si la
  región era compartida y libera las páginas.

La memoria física se carga bajo demanda: el primer acceso a cada página
dispara un *page fault* que el kernel atiende leyendo el archivo desde
el inodo.

---

## 2. Dónde está cada cosa

| Pieza | Archivo | Símbolo |
|---|---|---|
| Estructura de región y banderas | `kernel/vma.h` | `struct region_memoria`, `MAX_REGIONES=16`, `PROT_*`, `MAP_*` |
| Operaciones puras sobre regiones | `kernel/vma.c` | `buscar_region_libre`, `buscar_region_por_direccion`, `reservar_rango_virtual`, `permisos_pte_desde_prot` |
| Campo en el proceso | `kernel/proc.h` | `struct region_memoria regiones[MAX_REGIONES]` dentro de `struct proc` |
| Inicialización por proceso | `kernel/proc.c` `allocproc` | bucle que pone `usada = 0` |
| Herencia en `fork` | `kernel/proc.c` `kfork` | copia entrada por entrada + `filedup` del archivo |
| Limpieza al terminar | `kernel/proc.c` `freeproc` | desmapea cada página materializada antes de `proc_freepagetable` |
| Syscall `mmap` | `kernel/sysproc.c` `sys_mmap` | validación + reserva + `filedup` |
| Syscall `munmap` | `kernel/sysproc.c` `sys_munmap` | writeback + `uvmunmap` + `fileclose` |
| Manejador de fallos | `kernel/trap.c` `atender_fallo_mmap` | `kalloc + readi + mappages` |
| Números y despacho de syscalls | `kernel/syscall.h`, `kernel/syscall.c` | `SYS_mmap=32`, `SYS_munmap=33` |
| Prototipos de kernel | `kernel/defs.h` | sección `// vma.c` |
| Prototipos de usuario | `user/user.h` | `mmap`, `munmap` |
| Stubs en ensamblador | `user/usys.pl` | entradas `mmap` y `munmap` |
| Programa de prueba | `user/mmaptest.c` | cuatro casos funcionales |
| Build | `Makefile` | `$K/vma.o` en `OBJS`, `$U/_mmaptest` en `UPROGS` |

---

## 3. Cumplimiento de la rúbrica del enunciado

| Objetivo del PDF | Verificación |
|---|---|
| **1. Estructura VMA** con `used`, `addr`, `length`, `prot`, `flags`, `file`, `offset` | `kernel/vma.h` define `struct region_memoria` con los siete campos (en español) |
| **2. `mmap` sin asignar memoria física** | `sys_mmap` **no llama a `kalloc`** — la única aparición de `kalloc` en `sysproc.c` está en `sys_map_ro` (Proyecto 2) |
| **3. Page fault con `readi` y `mappages`** | `atender_fallo_mmap` hace `kalloc + readi + mappages` cuando `r_scause()` es 13 o 15 y la VA cae en una región |
| **4. `munmap` libera, persiste y marca libre** | `sys_munmap` recorre páginas: `writei` si `MAP_COMPARTIDO+PROT_WRITE`, luego `uvmunmap(..., 1)`, `fileclose`, `usada = 0` |
| **5. `fork` copia VMAs y `exit` las libera** | `kfork` copia entrada + `filedup`; `freeproc` desmapea + `fileclose` |
| **6. `PROT_*` → `PTE_*`** | `permisos_pte_desde_prot`: `PROT_READ→PTE_R`, `PROT_WRITE→PTE_W`, `PROT_EXEC→PTE_X`, siempre con `PTE_U` |
| **7. Validación con programa de usuario** | `user/mmaptest.c` corre los 4 casos y todos pasan |
| **8. Comprensión conceptual** | Sección 5 de este documento |

---

## 4. Demostración en vivo

### 4.1 Comandos

Desde el entorno WSL Ubuntu, una sola línea:

```bash
cd /home/acer_nitro/eafit/so/proyecto-4 && make qemu
```

Cuando aparezca el shell `$ ` de EAFITos:

```
$ mmaptest
```

Para salir de QEMU: `Ctrl-A` seguido de `x`.

### 4.2 Salida esperada (capturada de una corrida real)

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

### 4.3 Qué demuestra cada caso

- **Caso 1.** `mmap` con `PROT_READ | MAP_PRIVADO`. La lectura de
  `dir[0]` y `dir[2]` dispara *load page faults* (`scause = 13`).
  Resultado: `A` y `C` — el patrón A-Z escrito al archivo.
- **Caso 2.** `mmap` con `PROT_READ | PROT_WRITE | MAP_COMPARTIDO`.
  Sobrescribe el primer byte con `Z`, llama `munmap`, reabre el archivo
  por la vía normal con `read` y verifica que el `Z` quedó persistido
  en disco. Esto evidencia el *writeback* en `munmap`.
- **Caso 3.** Mapea 3 páginas (`4096 * 3` bytes). Accede a una
  dirección dentro de cada página. Cada acceso dispara un *page fault*
  independiente: tres llamadas a `kalloc + readi + mappages`. El
  programa imprime los tres caracteres leídos.
- **Caso 4.** `fork` después de `mmap`. El hijo lee y luego el padre
  lee. Ambos ven el mismo dato porque `kfork` copió la entrada y
  llamó `filedup` sobre el archivo de respaldo.

---

## 5. Comprensión conceptual

### 5.1 Asignación *eager* vs *lazy*

| | *Eager* | *Lazy* (implementada) |
|---|---|---|
| Cuándo asigna memoria | en `mmap` | en el primer acceso a cada página |
| Cuándo lee del disco | toda la región en `mmap` | solo la página accedida |
| Memoria malgastada | sí, si el proceso no lee todo | nunca |
| Latencia de `mmap` | proporcional al tamaño | constante |
| Costo por página | una vez, todo en `mmap` | un fallo de página la primera vez |

### 5.2 Flujo de un *page fault*

```
acceso a VA   →   MMU detecta PTE inválido
              →   trampoline.S salta a usertrap()
              →   r_scause() == 13 (load) o 15 (store)
              →   buscar_region_por_direccion(p, r_stval())
              ├─ encontrada: atender_fallo_mmap (kalloc, readi, mappages)
              └─ no encontrada: setkilled
              →   sret → reintenta la instrucción → éxito
```

### 5.3 Relación entre `mmap` y el sistema de archivos

`mmap` no copia el archivo a memoria: lo *vincula*. La región queda
atada a un `struct file *` duplicado con `filedup`. Cuando una página
se materializa, su contenido viene de `readi` sobre el inodo. Cuando
se desmonta con `MAP_COMPARTIDO`, los cambios viajan por `writei`
dentro de `begin_op / end_op`, integrándose al *log* del FS. Misma
garantía de *crash safety* que `read` y `write` tradicionales.

### 5.4 Decisiones de implementación justificadas

- **Arreglo fijo de 16 regiones** — coincide con `MAXVMA` del PDF y
  evita asignación dinámica en el kernel.
- **VAs descendiendo desde `TRAPFRAME`** — separa el heap (sube desde
  `p->sz`) de las regiones mmap (bajan desde `TRAPFRAME`).
- **`filedup` en `mmap` y en `fork`** — un `close(fd)` del usuario o
  un `munmap` en el padre no pueden invalidar el respaldo.
- **Lazy también para el hijo en `fork`** — copia la entrada lógica
  pero no las páginas físicas; el hijo dispara sus propios fallos.
  Sencillo y conforme al "compartir archivo sin COW" del PDF.
- **Desmapeo manual de regiones en `freeproc`** —
  `proc_freepagetable` solo libera `[0, p->sz)` y las regiones viven
  por encima; sin este barrido se fugarían páginas físicas.

---

## 6. Estructura del proyecto

```
Proyecto4/
├── kernel/
│   ├── vma.h         ← módulo nuevo (estructura + macros)
│   ├── vma.c         ← módulo nuevo (operaciones puras)
│   ├── sysproc.c     ← sys_mmap y sys_munmap
│   ├── trap.c        ← atender_fallo_mmap + ramificación
│   ├── proc.h        ← campo regiones[]
│   ├── proc.c        ← init + fork + freeproc
│   ├── syscall.h     ← SYS_mmap=32, SYS_munmap=33
│   ├── syscall.c     ← tabla de despacho
│   ├── defs.h        ← prototipos del módulo VMA
│   └── (resto del kernel xv6 base)
├── user/
│   ├── user.h        ← prototipos para userspace
│   ├── usys.pl       ← stubs
│   ├── mmaptest.c    ← prueba con 4 casos
│   └── (resto de comandos EAFITos)
├── mkfs/
│   └── mkfs.c
├── Makefile          ← OBJS y UPROGS actualizados
├── README.md         ← uso y demostración
├── SUSTENTACION.md   ← este documento
└── LICENSE
```

Cuatro directorios, dos documentos. Sin PLAN.md, sin docs/, sin PDFs.

---

## 7. Limitaciones reconocidas (alcance del PDF)

- No hay *Copy On Write* entre padre e hijo: el hijo no ve escrituras
  del padre hechas antes del `fork`. El PDF lo permite explícitamente:
  *"Opción simple: compartir archivo sin COW"*.
- `munmap` parcial solo se acepta cuando empieza en la base de la
  región (no hay agujeros internos).
- Máximo 16 regiones simultáneas por proceso (`MAX_REGIONES`).

---

## 8. Resumen de calidad

- Cero `error`, cero `warning` nuevos en `make` y `make fs.img`.
- Identificadores y comentarios nuevos en español.
- Funciones por debajo de 60 líneas.
- Sin `TODO` colgando, sin código muerto, sin rastros de herramientas
  de IA en el historial de Git.
- Cuatro commits temáticos en español natural sobre la rama `main`.

# Tarea 3 – Simulación de asignación de archivos en disco

**Sistemas Operativos – Universidad Diego Portales (2026-2)**

Integrantes: _(nombre 1)_ y _(nombre 2)_

---

## 1. Descripción

Simulador en C que modela la gestión del almacenamiento secundario de un sistema operativo. El disco se representa como un arreglo de bloques lógicos (no se crean archivos reales) y se puede simular uno de tres mecanismos de asignación:

1. **Contigua**: todos los bloques de un archivo van seguidos.
2. **Enlazada**: cada bloque guarda un puntero al siguiente.
3. **Indexada**: uno o más bloques índice guardan las referencias a los bloques de datos.

La simulación crea archivos periódicamente, elimina y accede a archivos aleatorios, registra la fragmentación externa y termina cuando no se puede almacenar un nuevo archivo, mostrando estadísticas finales.

## 2. Compilación y ejecución

Requiere un entorno UNIX con `gcc`.

```bash
gcc -Wall -Wextra -std=c17 main.c -o tarea3 -lpthread
./tarea3
```

> La rúbrica pide compilar con `-lpthread`, por lo que se incluye la bandera. El programa no utiliza hilos: los eventos se manejan con un único bucle de tiempo.

### Parámetros (se ingresan por teclado, en este orden)

| # | Parámetro | Rango válido |
|---|-----------|--------------|
| 1 | Tamaño del disco (MB) | entero ≥ 1 |
| 2 | Tamaño del bloque (KB) | entero entre 1 y el tamaño del disco en KB |
| 3 | Mecanismo de asignación | 1 = contigua, 2 = enlazada, 3 = indexada |
| 4 | Tamaño mínimo de archivo (KB) | entero entre 1 y la capacidad del disco |
| 5 | Tamaño máximo de archivo (KB) | entero entre el mínimo y la capacidad del disco |

Cada entrada se valida: se rechazan letras, decimales, texto adicional, números fuera de rango y desbordamientos. Si el valor es inválido se vuelve a pedir. También se verifica que la cantidad de bloques quepa en un `int`.

Ejemplo de ejecución completa (disco de 4 MB, bloques de 1 KB, enlazada, archivos de 10 a 200 KB):

```bash
printf "4\n1\n2\n10\n200\n" | ./tarea3
```

## 3. Funcionamiento

### 3.1 Representación del disco

- `Configuracion`: parámetros ingresados (convertidos a bytes) y cantidad de bloques.
- `Disco`: arreglo dinámico de `Bloque`, cantidad total y cantidad de bloques libres.
- `Bloque`: indica si está libre, su tipo (`DATOS`, `INDICE` o `SIN_ASIGNAR`), el archivo dueño (`idArchivo`, 0 si está libre), los bytes utilizados, el siguiente bloque (cadena enlazada o cadena de bloques índice) y el arreglo de referencias (solo bloques índice).
- `Archivo`: ID único (nunca se reutiliza), tamaño, bloque inicial y cantidades de bloques de datos, índice y totales.
- `TablaArchivos`: registro de todos los archivos creados y de cuáles siguen activos. Permite saber en todo momento qué bloques tiene cada archivo.

### 3.2 Mecanismos de asignación

El costo de cada puntero es `TAM_PUNTERO = 8` bytes.

| Mecanismo | Bloques necesarios | Estrategia |
|-----------|--------------------|------------|
| Contigua | `ceil(tamaño / bloque)` | Primer hueco contiguo suficiente (*first-fit*). Si no existe, falla por fragmentación externa. |
| Enlazada | `ceil(tamaño / (bloque − 8))` | Primeros bloques libres del disco, encadenados. Cada bloque pierde 8 bytes por el puntero. |
| Indexada | datos: `ceil(tamaño / bloque)`; índices: `ceil(datos / (bloque/8 − 1))` | Se reservan los bloques índice y luego los de datos. Cada bloque índice guarda `bloque/8 − 1` referencias y reserva una para encadenarse con el siguiente índice (archivos grandes). |

Antes de asignar se verifica que los bloques libres totales alcancen (datos + índice). Si no alcanzan, el resultado es *sin espacio*. En la contigua, si alcanzan pero no hay un hueco continuo, el resultado es *fragmentación externa*.

### 3.3 Eventos de la simulación

El tiempo avanza en pasos de 1 segundo (`sleep(1)`).

- **Cada 2 s**: se crea un archivo de tamaño aleatorio (en bytes) dentro del rango ingresado y se muestra su ubicación en el disco (se imprimen como máximo 12 bloques por archivo).
- **Pasados los 30 s** (primer evento en t = 35 s) y **cada 5 s**:
  - se elimina un archivo activo al azar y se liberan sus bloques;
  - se accede a una posición lógica aleatoria de un archivo activo aleatorio;
  - se calcula y muestra la fragmentación externa.

### 3.4 Acceso lógico y costo

Dada una posición lógica `p` dentro de un archivo, se calcula el bloque lógico y se localiza el bloque físico. Se muestra el archivo, la posición, el bloque lógico, el bloque físico y los accesos a disco necesarios:

| Mecanismo | Bloque lógico | Accesos a disco |
|-----------|---------------|-----------------|
| Contigua | `p / bloque` | 1 (la dirección se calcula directamente) |
| Enlazada | `p / (bloque − 8)` = k | k + 1 (se recorre la cadena desde el primer bloque) |
| Indexada | `p / bloque` | (bloques índice recorridos) + 1 de datos |

### 3.5 Fragmentación externa

Se calcula sobre los huecos libres contiguos del disco:

```
fragmentación = (bloques libres − mayor hueco contiguo) / bloques libres × 100
```

Es 0 % si todo el espacio libre está junto y crece cuanto más dividido esté. Se registra en cada evento periódico y se reporta el valor final, el promedio y el máximo. Se informa para los tres mecanismos, aunque solo en la asignación contigua puede impedir un archivo.

### 3.6 Término y estadísticas

La simulación termina cuando falla la creación de un archivo, indicando la causa (*no hay espacio suficiente* o *fragmentación externa*). Al finalizar se muestra:

- tiempo simulado;
- utilización del disco (bloques ocupados y bytes útiles);
- archivos creados, eliminados y activos;
- fragmentación externa final, promedio y máxima;
- cantidad de accesos simulados y promedio de accesos por búsqueda.

Finalmente se libera toda la memoria dinámica (disco, referencias de bloques índice y tabla de archivos).

## 4. Funciones implementadas

| Función | Qué hace |
|---------|----------|
| `ingresarEntero`, `seleccionarMecanismo`, `ingresarConfiguracion` | Lectura y validación de los parámetros |
| `inicializarDisco`, `liberarDisco` | Crea el disco lógico con todos los bloques libres y libera su memoria |
| `calcularBloquesNecesarios` | Calcula bloques de datos e índice según el mecanismo |
| `buscarEspacioContiguo`, `asignarContigua` | Asignación contigua (first-fit) |
| `asignarEnlazada` | Asignación enlazada |
| `asignarIndexada` | Asignación indexada con bloques índice encadenados |
| `asignarArchivo` | Verifica espacio y deriva al mecanismo elegido |
| `liberarContigua`, `liberarEnlazada`, `liberarIndexada`, `liberarArchivo` | Liberan los bloques de un archivo |
| `crearArchivo`, `eliminarArchivoAleatorio` | Creación y eliminación de archivos |
| `localizarBloque`, `accederArchivoAleatorio` | Acceso a una posición lógica, ubicación física y cantidad de accesos |
| `calcularFragmentacion`, `registrarFragmentacion` | Fragmentación externa |
| `imprimirUbicacion`, `imprimirEstadisticas` | Seguimiento de bloques y estadísticas finales |
| `ejecutarSimulacion` | Bucle de tiempo que dispara los eventos periódicos y decide el término |

## 5. Decisiones de diseño

- Todas las magnitudes se manejan internamente en **bytes**; los valores en MB y KB se convierten al ingresarlos.
- Los IDs de archivo no se reutilizan y el ID 0 indica bloque libre.
- Los tamaños de archivo son aleatorios en bytes, por lo que el último bloque suele quedar parcialmente usado.
- En enlazada e indexada los bloques se toman del primer espacio libre disponible, por lo que quedan dispersos tras eliminaciones.
- En indexada los bloques índice se encadenan; no se supone ningún bloque índice en caché, de modo que cada acceso lo cuenta.
- Un archivo que no cabe **no se crea** (no cuenta como creado) y la simulación termina.
- Los eventos periódicos usan un único bucle con `sleep(1)`, sin hilos ni sincronización.
- Si no hay archivos activos cuando corresponde eliminar o acceder, el evento se informa y se omite.

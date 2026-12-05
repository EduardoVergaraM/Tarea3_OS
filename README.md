# Tarea 3 – Simulación de asignación de archivos en disco

**Sistemas Operativos – Universidad Diego Portales (2026-2)**

**Integrantes:** Francisco Olmos y Eduardo Vergara

---

## 1. Descripción

Simulador desarrollado en C que representa la gestión del almacenamiento secundario de un sistema operativo. El disco se modela lógicamente mediante un arreglo de bloques en memoria; no se crean archivos físicos ni se escriben datos reales en un dispositivo de almacenamiento.

Al iniciar, el usuario configura el tamaño del disco, el tamaño de los bloques, el mecanismo de asignación y el rango de tamaños de los archivos. Durante la simulación se generan archivos de tamaño aleatorio, se asignan sus bloques, se realizan eliminaciones y accesos periódicos, y se calculan estadísticas de utilización y fragmentación.

Se implementan los tres mecanismos solicitados:

1. **Asignación contigua:** los bloques de cada archivo se ubican consecutivamente.
2. **Asignación enlazada:** los bloques pueden quedar dispersos y se relacionan mediante referencias al siguiente bloque.
3. **Asignación indexada:** uno o más bloques índice almacenan referencias a los bloques de datos del archivo.

La simulación finaliza cuando no es posible asignar uno de los archivos generados, ya sea por falta de espacio total o, en la asignación contigua, por fragmentación externa.

## 2. Compilación y ejecución

Se requiere un entorno UNIX y un compilador GCC compatible con C17.

```bash
gcc -Wall -Wextra -std=c17 main.c -o tarea3 -lpthread
./tarea3
```

## 3. Parámetros de entrada

Antes de iniciar la simulación, el programa solicita los siguientes parámetros:

| N.º | Parámetro | Unidad / valores | Descripción |
|---:|---|---|---|
| 1 | Tamaño del disco | MB | Capacidad total del disco simulado. |
| 2 | Tamaño de bloque | KB | Tamaño de cada bloque lógico. |
| 3 | Mecanismo de asignación | 1, 2 o 3 | 1: contigua; 2: enlazada; 3: indexada. |
| 4 | Tamaño mínimo de archivo | KB | Límite inferior para los tamaños aleatorios. |
| 5 | Tamaño máximo de archivo | KB | Límite superior para los tamaños aleatorios. |

### Validaciones

Las entradas deben ser números enteros dentro de los rangos permitidos. Se rechazan letras, decimales, texto adicional, valores fuera de rango y valores que produzcan desbordamientos durante las conversiones. Cuando una entrada es inválida, se solicita nuevamente.

También se verifica que:

- El tamaño del disco y el tamaño de bloque sean positivos.
- El tamaño del bloque no supere la capacidad del disco.
- La cantidad de bloques calculada pueda representarse mediante el tipo `int` utilizado por el programa.
- El tamaño mínimo de archivo sea positivo.
- El tamaño máximo sea mayor o igual al mínimo y no supere el límite inicial calculado a partir de la capacidad asignable.

El límite inicial del tamaño de archivo se calcula usando la capacidad formada por los bloques completos. La asignación vuelve a calcular los bloques necesarios según el mecanismo elegido e incluye el espacio reservado para punteros y bloques índice. Por ello, un tamaño válido para el ingreso puede no ser asignable en el estado actual del disco.

### Unidades y capacidad del disco

El programa utiliza las siguientes equivalencias:

- 1 MB = 1024 KB.
- 1 KB = 1024 bytes.

Después del ingreso, los tamaños se convierten a bytes y los cálculos internos se realizan en esa unidad. La cantidad de bloques se obtiene mediante división entera:

```text
cantidad de bloques = tamaño del disco en bytes / tamaño del bloque en bytes
```

Si el tamaño del disco no es múltiplo del tamaño de bloque, el espacio residual que no alcanza para formar un bloque completo no se representa en el arreglo lógico y no puede asignarse a archivos.

## 4. Representación y funcionamiento

### 4.1. Representación del disco y los archivos

El programa utiliza las siguientes estructuras principales:

- **`Configuracion`:** conserva los parámetros ingresados y validados, convertidos a bytes cuando corresponde.
- **`Disco`:** contiene el arreglo dinámico de bloques, la cantidad total de bloques y el contador de bloques libres.
- **`Bloque`:** registra si está libre, su tipo (`SIN_ASIGNAR`, `DATOS` o `INDICE`), el identificador del archivo propietario, los bytes utilizados y las referencias necesarias para los mecanismos enlazado e indexado.
- **`Archivo`:** almacena el identificador único, el tamaño, el bloque inicial y las cantidades de bloques de datos, índice y bloques asignados.
- **`TablaArchivos`:** mantiene el registro de los archivos creados y señala cuáles continúan activos.

El arreglo de bloques representa el espacio lógico del disco; la tabla de archivos mantiene los metadatos de los archivos. Los datos no se almacenan físicamente. Los identificadores de archivo no se reutilizan y el ID `0` identifica bloques libres.

### 4.2. Mecanismos de asignación

El costo de cada puntero se define mediante `TAM_PUNTERO = 8` bytes.

| Mecanismo | Cálculo de bloques | Estrategia |
|---|---|---|
| **Contigua** | `ceil(tamaño / tamaño_bloque)` | Busca el primer espacio con suficientes bloques consecutivos (*first-fit*). |
| **Enlazada** | `ceil(tamaño / (tamaño_bloque - 8))` | Toma bloques libres y los encadena. Cada bloque reserva 8 bytes para la referencia al siguiente. |
| **Indexada** | Datos: `ceil(tamaño / tamaño_bloque)`. Índices: `ceil(bloques_datos / (tamaño_bloque / 8 - 1))`. | Reserva bloques índice y bloques de datos. Cada bloque índice almacena referencias a bloques de datos y reserva una referencia para enlazar el siguiente bloque índice. |

En la asignación indexada se pueden utilizar varios bloques índice encadenados, por lo que no se establece un límite fijo de bloques índice por archivo. La cantidad queda limitada por la capacidad disponible del disco.

Antes de asignar, se verifica si la cantidad total de bloques libres alcanza para los bloques de datos y, cuando corresponde, los bloques índice. Si no alcanza, la asignación falla por falta de espacio. En la asignación contigua, si hay suficientes bloques libres en total pero no existe un espacio consecutivo adecuado, falla por fragmentación externa.

### 4.3. Eventos de la simulación

El tiempo avanza en pasos de un segundo mediante `sleep(1)`. Los eventos se ejecutan en un único ciclo secuencial, sin crear hilos.

- **Cada 2 segundos:** se genera un archivo con tamaño pseudoaleatorio dentro del rango ingresado y se intenta asignar en el disco. Se muestra su ubicación; para evitar una salida excesiva, se imprimen como máximo 12 bloques por archivo.
- **Después de los primeros 30 segundos:** comienzan los eventos periódicos de eliminación y acceso. El primero ocurre en `t = 35 s` y luego se repite cada 5 segundos.
  - Se elimina un archivo activo seleccionado aleatoriamente y se liberan sus bloques.
  - Se accede a una posición lógica aleatoria de un archivo activo seleccionado aleatoriamente.
  - Se calcula y muestra la fragmentación externa.

Si no hay archivos activos cuando corresponde eliminar o acceder, se informa y se omite esa operación.

### 4.4. Acceso lógico y costo

Para cada acceso se selecciona un archivo activo y una posición lógica aleatoria dentro de su tamaño. El programa localiza el bloque físico correspondiente y muestra el archivo, la posición lógica, el bloque lógico, el bloque físico y la cantidad de accesos a disco contabilizados.

| Mecanismo | Localización | Costo contabilizado |
|---|---|---|
| **Contigua** | Se calcula directamente el bloque a partir del bloque inicial y el desplazamiento lógico. | 1 acceso. |
| **Enlazada** | Se recorre la cadena desde el primer bloque hasta llegar al bloque lógico buscado. | Bloques recorridos desde el inicio, incluyendo el acceso al bloque buscado. |
| **Indexada** | Se recorre la cadena de bloques índice hasta el índice que contiene la referencia y luego se accede al bloque de datos. | Bloques índice recorridos + 1 acceso al bloque de datos. |

No se considera que los bloques índice permanezcan en caché: cada búsqueda contabiliza los accesos a los bloques índice que necesita recorrer.

### 4.5. Fragmentación externa

La fragmentación externa se calcula a partir de los bloques libres que no pertenecen al mayor hueco contiguo:

```text
fragmentación externa (%) =
    (bloques libres - mayor hueco contiguo) / bloques libres * 100
```

Si no quedan bloques libres, el porcentaje se considera 0 %. También se registra la cantidad de huecos libres y el tamaño del mayor hueco, medido en bloques. La métrica se informa para los tres mecanismos, aunque es en la asignación contigua donde puede impedir una asignación.

### 4.6. Término y estadísticas

La simulación termina cuando falla la creación de un archivo. Se informa si la causa fue falta de espacio total o fragmentación externa en la asignación contigua.

Al finalizar se muestran:

- Tiempo simulado.
- Utilización del disco, expresada como bloques ocupados respecto del total.
- Bytes registrados como utilizados en los bloques.
- Cantidad de archivos creados, eliminados y activos.
- Fragmentación externa final, promedio y máxima.
- Cantidad de accesos simulados y promedio de accesos por búsqueda.

Al terminar normalmente se libera la memoria dinámica utilizada por el disco, las referencias de los bloques índice y la tabla de archivos.

## 5. Decisiones de diseño

- Todas las magnitudes de tamaño se manejan internamente en **bytes**; los valores ingresados en MB y KB se convierten al inicio.
- El disco se representa mediante un arreglo dinámico de estructuras `Bloque`. Su cantidad de elementos se determina al iniciar y permanece fija durante la simulación.
- Los bloques índice y las referencias se representan mediante metadatos en memoria; cada referencia tiene un costo simulado de 8 bytes.
- Los archivos reciben identificadores únicos que no se reutilizan. El ID `0` queda reservado para bloques libres.
- Los tamaños de archivo se generan en bytes dentro del rango configurado. Por ello, el último bloque de datos puede quedar parcialmente utilizado.
- La tabla conserva los registros de los archivos creados y utiliza un indicador para distinguir los que siguen activos. Su capacidad inicial es de 64 registros y se duplica cuando necesita crecer.
- Un archivo cuya asignación falla no se registra como creado y provoca el término de la simulación.
- Los eventos periódicos se ejecutan secuencialmente mediante un único ciclo con `sleep(1)`; no se utilizan hilos ni sincronización.

## 6. Funciones implementadas

Las funciones del programa se organizan según la responsabilidad que cumplen:

### 6.1. Conversión, ingreso y configuración

| Función | Descripción |
|---|---|
| `MB_a_KB` | Convierte una cantidad expresada en MB a KB, utilizando la equivalencia de 1024. |
| `KB_a_bytes` | Convierte una cantidad expresada en KB a bytes. |
| `MB_a_bytes` | Convierte directamente una cantidad expresada en MB a bytes mediante las funciones de conversión anteriores. |
| `ingresarEntero` | Lee un valor entero, comprueba que la entrada sea válida y que esté dentro del rango indicado. Si no cumple, vuelve a solicitarlo. |
| `seleccionarMecanismo` | Muestra el menú de asignación y obtiene una opción válida entre contigua, enlazada e indexada. |
| `ingresarConfiguracion` | Solicita y valida los parámetros iniciales, realiza las conversiones a bytes y calcula la cantidad de bloques del disco. |

### 6.2. Inicialización y administración del disco y los archivos

| Función | Descripción |
|---|---|
| `inicializarDisco` | Crea el arreglo dinámico de bloques, comprueba el tamaño de memoria solicitado e inicializa todos los bloques como libres. |
| `inicializarArchivo` | Crea la estructura de metadatos de un archivo y establece sus valores iniciales, antes de asignarle bloques. |
| `iniciarTabla` | Reserva memoria para la tabla de archivos y el indicador que identifica cuáles continúan activos. La capacidad inicial es de 64 registros. |
| `agregarATabla` | Registra un archivo cuya asignación fue exitosa. Si la tabla se llena, duplica su capacidad mediante `realloc`. |
| `liberarTabla` | Libera la memoria dinámica utilizada por los arreglos de la tabla de archivos. |
| `liberarDisco` | Libera las referencias dinámicas de los bloques índice que permanezcan asignados y el arreglo de bloques del disco. |

### 6.3. Cálculo y asignación de bloques

| Función | Descripción |
|---|---|
| `divisionTecho` | Realiza una división entera con aproximación hacia arriba, para calcular la cantidad de bloques necesarios. |
| `calcularBloquesNecesarios` | Calcula cuántos bloques de datos y, cuando corresponde, cuántos bloques índice requiere un archivo según el mecanismo seleccionado. |
| `buscarEspacioContiguo` | Busca mediante la estrategia *first-fit* una secuencia de bloques libres consecutivos del tamaño solicitado. |
| `siguienteBloqueLibre` | Busca la siguiente posición libre del disco a partir de un índice indicado. |
| `tomarBloqueLibre` | Obtiene un bloque libre utilizando un cursor y avanza la posición de búsqueda. |
| `marcarBloque` | Marca un bloque como ocupado, registra su tipo, archivo propietario y bytes utilizados, y actualiza el contador de bloques libres. |
| `asignarContigua` | Asigna los bloques consecutivos de un archivo y registra su bloque inicial y cantidades de bloques. |
| `asignarEnlazada` | Asigna bloques libres dispersos y los conecta mediante el atributo `siguienteBloque`, reservando 8 bytes por referencia. |
| `asignarIndexada` | Reserva los bloques índice y de datos, almacena las referencias a los bloques de datos y encadena los bloques índice cuando se necesitan varios. |
| `asignarArchivo` | Calcula los bloques requeridos, comprueba si existe espacio libre suficiente y deriva la operación al mecanismo seleccionado. Retorna el resultado de la asignación. |

### 6.4. Liberación de archivos

| Función | Descripción |
|---|---|
| `vaciarBloque` | Libera las referencias dinámicas de un bloque índice, si existen, y restablece los atributos del bloque a sus valores iniciales. |
| `liberarContigua` | Libera el conjunto de bloques consecutivos pertenecientes a un archivo. |
| `liberarEnlazada` | Recorre la cadena de bloques de un archivo, libera cada bloque y actualiza el contador de bloques libres. |
| `liberarIndexada` | Recorre los bloques índice, libera los bloques de datos referenciados y luego libera los propios bloques índice. |
| `liberarArchivo` | Selecciona la función de liberación correspondiente al mecanismo de asignación configurado. |

### 6.5. Generación, selección y eventos sobre archivos

| Función | Descripción |
|---|---|
| `aleatorioEntre` | Genera un número pseudoaleatorio dentro de un intervalo inclusivo de valores. Se utiliza para determinar tamaños, archivos y posiciones aleatorias. |
| `elegirArchivoActivo` | Selecciona aleatoriamente un archivo que todavía esté activo en la tabla. Retorna su posición en la tabla o `-1` si no hay archivos activos. |
| `crearArchivo` | Genera un tamaño aleatorio, inicializa los metadatos, intenta asignar el archivo y lo registra en la tabla solamente si la asignación tiene éxito. |
| `eliminarArchivoAleatorio` | Selecciona un archivo activo al azar, libera sus bloques y lo marca como inactivo en la tabla. |

### 6.6. Acceso, seguimiento y estadísticas

| Función | Descripción |
|---|---|
| `imprimirUbicacion` | Muestra la ubicación de los bloques de un archivo según su mecanismo de asignación. Para evitar una salida extensa, limita la visualización de cadenas y referencias a 12 bloques. |
| `localizarBloque` | Localiza el bloque físico correspondiente a una posición lógica y contabiliza los accesos a disco según el mecanismo utilizado. |
| `accederArchivoAleatorio` | Selecciona un archivo activo y una posición lógica aleatoria, muestra el bloque físico localizado y registra el costo del acceso. |
| `calcularFragmentacion` | Recorre el disco para calcular la cantidad de huecos libres, el mayor hueco contiguo y el porcentaje de fragmentación externa. |
| `registrarFragmentacion` | Acumula las mediciones de fragmentación para calcular posteriormente el promedio y conservar el máximo registrado. |
| `imprimirEstadisticas` | Muestra el resumen final de tiempo, utilización, archivos creados y eliminados, fragmentación y accesos realizados. |
| `ejecutarSimulacion` | Ejecuta el ciclo temporal, dispara los eventos de creación, eliminación y acceso, registra la fragmentación y finaliza cuando falla una asignación. |
| `main` | Coordina el ingreso de parámetros, la inicialización del disco, la ejecución de la simulación y la liberación de memoria. |

## 7. Video de demostración

**Enlace al video:** https://drive.google.com/file/d/198yiDY4i9iGxHMADB1MD5VcROvx9ZT93/view?usp=sharing



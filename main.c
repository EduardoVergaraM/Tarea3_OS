#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <limits.h>
#include <errno.h>
#include <ctype.h>
#include <stdint.h>

#define TAM_PUNTERO 8 // costo en bytes de cada referencia del disco simulado

typedef enum {//tipos de asignacion
    CONTIGUA = 1,
    ENLAZADA = 2,
    INDEXADA = 3
} MecanismoAsignacion;


typedef enum {//tipo de bloque, usado en la estructura bloque
    SIN_ASIGNAR = 0,
    DATOS = 1,
    INDICE = 2
} TipoBloque;


//estructura que simula en parte a un inodo, contiene informacion de cada bloque
typedef struct {
    bool libre;//se inicia en true, ya que al crear el disco, todos los bloques estan libres
    TipoBloque tipo;
    int idArchivo; //identifica a que archivo pertenece a cada bloque. ID = 0 si no pertenece a ningun archivo
    long bytesUtilizados;
    int siguienteBloque;      // indica el siguiente bloque de la cadena en la asignación enlazada, mientas que en la indexada indica el siguiente bloque indice perteneciente a un mismo archivo
    int *referencias;         // arreglo dinamico con las posiciones de los bloques de datos que referencia (asignación indexada), NULL para el resto
    int cantidadReferencias;  // cantidad de elementos de referencias (0 si no es un bloque indice)
} Bloque;

//Contiene la configuracion de la simulacion (disco, bloques y archivos)
typedef struct {
    long tamDisco;
    long tamBloque;
    long tamMinArchivo;
    long tamMaxArchivo;
    int cantidadBloques;
    MecanismoAsignacion mecanismo;
} Configuracion;

// estructura que representa el disco lógico y su estado durante la simulacion
typedef struct {
    Bloque *bloques;      // Puntero al arreglo dinámico de bloques
    int cantidadBloques;  // Cantidad total de bloques del disco
    int bloquesLibres;    // Cantidad de bloques disponibles
} Disco;

typedef struct {
    int idArchivo;               // ID unico, nunca se reutiliza y el  ID0 esta reservado para espacios que estén libres
    long tamArchivo;             // tamaño del archivo en bytes
    int bloqueInicial;           // contigua: primer bloque de datos. -1 mientras no este asignado
    int cantidadBloquesDatos;    // bloques que almacenan datos del archivo
    int cantidadBloquesIndice;   // bloques indice, solo se usa para la asinación indexada, mientras no este asignado es 0
    int cantidadBloquesAsignados;// total de bloques asignados al archivo, incluyendo los bloques índice para la asignación indexada
} Archivo;

typedef struct {
    long datos; //bloques regulares necesarios 
    long indice; //bloques tipo indice necesarios
} BloquesNecesarios; //solo sirve para guardar la cantidad de bloques necesarios que se usarán posteriormente para ver si estos pueden ser asignados o no en función del tipo de asignación elegido 

typedef enum {
    ASIG_OK = 0,                 // los bloques si alcanzan
    ASIG_SIN_ESPACIO,            // los bloques libres totales no alcanzan
    ASIG_FRAGMENTACION_EXTERNA   // alcanzan en total, pero no existe un hueco contiguo suficiente
} ResultadoAsignacion;


//Funciones para parsear unidades de medida
long MB_a_KB(long tamaño) {
    return tamaño * 1024;
}


long KB_a_bytes(long tamaño) {
    return tamaño * 1024;
}


long MB_a_bytes(long tamaño) {
    return KB_a_bytes(MB_a_KB(tamaño));
}

//lógica de verificación de ingreso de enteros, validaciones de rangos y manejo de errores
long ingresarEntero(long minimo, long maximo) {

    char entrada[128];
    char *fin;
    long valor;

    while (true) {

        printf("Ingrese un valor [%ld - %ld]: ",minimo, maximo);

        if (scanf("%127s", entrada) != 1) {
            printf("Error de lectura. Fin del programa.\n");
            exit(EXIT_FAILURE);
        }

        // Verificar que no existan caracteres adicionales.
        int caracter;
        bool entradaInvalida = false;

        while ((caracter = getchar()) != '\n' && caracter != EOF) {

            if (!isspace(caracter)) {
                entradaInvalida = true;
            }
        }

        // Convertir la entrada a un entero long.
        errno = 0;
        valor = strtol(entrada, &fin, 10);

        // Validar que la entrada sea un entero.
        if (entradaInvalida || fin == entrada || *fin != '\0' || errno == ERANGE) {

            printf("Error: debe ingresar un numero entero.\n");
            continue;
        }

        // Validar el rango permitido.
        if (valor < minimo || valor > maximo) {

            printf("Error: valor fuera del rango permitido.\n");
            continue;
        }

        return valor;
    }
}

MecanismoAsignacion seleccionarMecanismo(void) {

    printf("\nSeleccione el mecanismo de asignacion:\n");
    printf("1. Asignacion contigua\n");
    printf("2. Asignacion enlazada\n");
    printf("3. Asignacion indexada\n");

    return (MecanismoAsignacion) ingresarEntero(1, 3);
}

//Durante la configuracion del programa, la medida estandar con la que trabajará el programa es en bytes, por lo que los valores que sele piden al usuario se pasaran a bytes
Configuracion ingresarConfiguracion(void) {

    Configuracion config;


    printf("\nIngrese el tamaño del disco (MB).\n");

    config.tamDisco = ingresarEntero(1, LONG_MAX / (1024L * 1024L)); //recepcion, validacion y almacenamiento del tamaño del disco en la estructura de configuracion

    config.tamDisco = MB_a_bytes(config.tamDisco); // se convierte el valor ingresado a bytes para poder trabajar con el disco en bytes 

    long maxBloqueKB = config.tamDisco / 1024; //se convierte el valor del disco de bytes a KB para ser usado en las validaciones del tamaño del bloque a continuacion

    while (true) {

        printf("\nIngrese el tamaño del bloque (KB).\n");

        config.tamBloque = ingresarEntero(1, maxBloqueKB); //recepcion, validacion y almacenamiento del tamaño del bloque en la estructura de configuracion

        config.tamBloque = KB_a_bytes(config.tamBloque); //se convierte el valor ingresado a bytes para poder trabajar con los bloques en bytes

        long cantidad = config.tamDisco / config.tamBloque; //se calcula la cantidad de bloques que tiene el disco

        //se verifica que la cantidad de bloques no excede el valor maximo de un entero, ya que la cantidad de bloque se almacena en una variable int
        if (cantidad > INT_MAX) { 
            printf("Error: demasiados bloques.\n");
            printf("Ingrese un tamaño de bloque mayor.\n");
            continue;
        }

        //se guarda la cantidad de bloques que tendrá el disco
        config.cantidadBloques = (int) cantidad;

        break;
    }

    printf("\nCantidad total de bloques: %d\n", config.cantidadBloques); //se muestra al usuario la cantidad de bloques que tendrá el disco

    config.mecanismo = seleccionarMecanismo();//se deriva a la funcion de seleccion del mecanismo de asignacion, una vez hechas las validaciones, se guarda la decisión

    //se calcula cuanto espacio del disco es asignable en archivos, ya que en función del tamaño del bloque ingresado por el usuario, se puede generar espacio residual que no se puede asignar a archivos 
    long capacidadAsignable = config.cantidadBloques * config.tamBloque;
    //todavia no esta hecha la logica en funcion de cada asignacion

    long maxArchivoKB = capacidadAsignable / 1024;//calcula el tamaño maximo del archivo en KB para ser usado a continuacion

    printf("\nIngrese el tamaño minimo de archivo (KB).\n");

    config.tamMinArchivo = ingresarEntero(1, maxArchivoKB); //validacion del valor ingresado

    config.tamMinArchivo = KB_a_bytes(config.tamMinArchivo); //se parsea el valor de KB a bytes

    printf("\nIngrese el tamaño maximo de archivo (KB).\n");

    config.tamMaxArchivo = ingresarEntero(config.tamMinArchivo / 1024,maxArchivoKB);//validacion del valor ingresado

    config.tamMaxArchivo = KB_a_bytes(config.tamMaxArchivo);//se parsea el valor de KB a bytes
    return config;
}

//Con la configuracion ya definida, se creará una estructura disco para poder actualizar constantemente el estado del disco durante la simulacion sin perder los parámetros iniciales
Disco inicializarDisco(Configuracion config) {

    Disco disco;

    // Se obtiene la cantidad total de bloques desde la configuración inicial del programa
    disco.cantidadBloques = config.cantidadBloques;

    disco.bloquesLibres = disco.cantidadBloques; // todos los bloques se encuentran libres al inicio

    // Se verifica que la cantidad de memoria solicitada no genere un desbordamiento numérico
    if ((size_t) disco.cantidadBloques > SIZE_MAX / sizeof(Bloque)) {

        printf("Error: desbordamiento en el tamaño de memoria solicitado.\n");
        exit(EXIT_FAILURE);
    }

    // Se reserva memoria para el arreglo dinámico de bloques
    disco.bloques = malloc(disco.cantidadBloques * sizeof(Bloque));

    // Se verifica que la reserva de memoria haya sido exitosa
    if (disco.bloques == NULL) {

        printf("Error: no se pudo reservar memoria para el disco.\n");
        exit(EXIT_FAILURE);
    }

    // Se inicializan los atributos de cada bloque del disco
    for (int i = 0; i < disco.cantidadBloques; i++) {

        disco.bloques[i].libre = true;
        disco.bloques[i].tipo = SIN_ASIGNAR;
        disco.bloques[i].idArchivo = 0;
        disco.bloques[i].bytesUtilizados = 0;
        disco.bloques[i].siguienteBloque = -1;
        disco.bloques[i].referencias = NULL;
        disco.bloques[i].cantidadReferencias = 0;
    }

    // Se retorna el disco inicializado
    return disco;
}
//Se encarga de asignar los valores poder defecto de un archivo
Archivo inicializarArchivo(int id, long tamArchivo) {
 
    Archivo archivo;
 
    archivo.idArchivo = id;
    archivo.tamArchivo = tamArchivo;
    archivo.bloqueInicial = -1; //se inicia en -1 porque todavía no se asigna ningún bloque al archivo
    archivo.cantidadBloquesDatos = 0;
    archivo.cantidadBloquesIndice = 0;
    archivo.cantidadBloquesAsignados = 0;
 
    return archivo;
}

//FUnción que divide y aproxima hacia arriba en caso de que el resultado de decimal
static long divisionTecho(long a, long b) {
 
    long cociente = a / b;
 
    if (a % b != 0) {
        cociente++;
    }
 
    return cociente;
}


//Calcula la cantidad de bloques necesarios de cada tipo, pero no revisa si es que estos logran ser asignados en el disco como tal
BloquesNecesarios calcularBloquesNecesarios(const Configuracion *config, long tamArchivo) {
 
    BloquesNecesarios necesarios;
 
    switch (config->mecanismo) {//se calcula la cantidad de bloques necesarios en función del tipo de asignación elegida
 
        case ENLAZADA:
            necesarios.datos = divisionTecho(tamArchivo, config->tamBloque - TAM_PUNTERO);
            necesarios.indice = 0;
            break;
 
        case INDEXADA: {
            long referenciasPorIndice = config->tamBloque / TAM_PUNTERO - 1;
            necesarios.datos = divisionTecho(tamArchivo, config->tamBloque);
            necesarios.indice = divisionTecho(necesarios.datos, referenciasPorIndice);
            break;
        }
 
        case CONTIGUA:
        default:
            necesarios.datos = divisionTecho(tamArchivo, config->tamBloque);
            necesarios.indice = 0;
            break;
    }
 
    return necesarios;
}

//Se encarga de verificar si hay espacio contiguo para asignar los bloques de un archivo en el disco (usa first-fit)
static int buscarEspacioContiguo(const Disco *disco, int n) {
 
    int contador = 0; // cantidad de bloques libres consecutivos encontrados hasta ahora
 
    for (int i = 0; i < disco->cantidadBloques; i++) {
 
        if (disco->bloques[i].libre) {
 
            contador++;
 
            // el contador llegó al tamaño pedido por lo que el hueco empieza n-1 bloques atrás
            if (contador == n) {
                return i - n + 1;
            }
 
        } else {
            contador = 0; // un bloque ocupado reinicia el contador y la búsqueda del espacio contiguo
        }
    }
 
    return -1; //no se encontró espacio contiguo suficiente
}

//busca la primera posición libre a partir de la posición guardada en "desde", si encuentra una retorna la posición, si no, retorna -1
static int siguienteBloqueLibre(const Disco *disco, int desde) {
 
    for (int i = desde; i < disco->cantidadBloques; i++) {
 
        if (disco->bloques[i].libre) {
            return i;
        }
    }
 
    return -1;
}

//Obtiene el bloque libre y avanza en uno la posición del cursor para no revisar bloques ya asignados
static int tomarBloqueLibre(const Disco *disco, int *cursor) {
 
    int posicion = siguienteBloqueLibre(disco, *cursor);
 
    if (posicion == -1) {//En caso de que no encuentre bloques libres 
        fprintf(stderr, "Error interno: no quedan bloques libres pero bloquesLibres indicaba que si.\n");
        exit(EXIT_FAILURE);
    }
 
    *cursor = posicion + 1;
 
    return posicion;
}

//Marca un bloque como ocupado, le asigna sus parámetros y disminuye la cantidad de bloques libres en el disco
static void marcarBloque(Disco *disco, int posicion, int idArchivo, TipoBloque tipo, long bytesUtilizados) {
 
    disco->bloques[posicion].libre = false;
    disco->bloques[posicion].tipo = tipo;
    disco->bloques[posicion].idArchivo = idArchivo;
    disco->bloques[posicion].bytesUtilizados = bytesUtilizados;
 
    disco->bloquesLibres--;
}




//
ResultadoAsignacion asignarContigua(Disco *disco, Archivo *archivo, long tamBloque, BloquesNecesarios necesarios) {
 
    int n = (int) necesarios.datos; // se carga la cantidad de bloques necesarios
 
    int inicio = buscarEspacioContiguo(disco, n); //verifica que es posible la asignación
 
    // hay bloques libres suficientes en total, pero repartidos en huecos mas chicos que n
    if (inicio == -1) {
        return ASIG_FRAGMENTACION_EXTERNA;
    }
 
    long restante = archivo->tamArchivo; //se carga la cantidad de bytes disponibles en el archivo
 
    for (int i = inicio; i < inicio + n; i++) {
 
        // usados guarda la cantidad de bytes restantes en caso de que esta sea menor al tamaño del bloque, en caso contrario, guarda el tamaño del bloque directamente
        long usados = (restante < tamBloque) ? restante : tamBloque;
 
        disco->bloques[i].libre = false;
        disco->bloques[i].tipo = DATOS;
        disco->bloques[i].idArchivo = archivo->idArchivo;
        disco->bloques[i].bytesUtilizados = usados;
 
        restante -= usados;
    }
 
    disco->bloquesLibres -= n; //se resta la cantidad de bloques libres en el disco
 
    archivo->bloqueInicial = inicio;
    archivo->cantidadBloquesDatos = n;
    archivo->cantidadBloquesIndice = 0;
    archivo->cantidadBloquesAsignados = n;
 
    return ASIG_OK;
}

//Asigna bloques de manera enlazada de forma dispersa
ResultadoAsignacion asignarEnlazada(Disco *disco, Archivo *archivo, long tamBloque, BloquesNecesarios necesarios) {
 
    int n = (int) necesarios.datos;
    long capacidad = tamBloque - TAM_PUNTERO; // bytes de datos que caben en cada bloque restando el tamaño de la referencia al siguiente bloque
    long restante = archivo->tamArchivo;
    int cursor = 0;  // posición del cursor para buscar bloques libres
    int primero = -1; //guarda la posición del primer bloque de la cadena
    int anterior = -1; //guarda la posición del bloque anterior para poder encadenarlos
 
    for (int k = 0; k < n; k++) {
 
        int actual = tomarBloqueLibre(disco, &cursor); //busca el primer bloque libre usando cursor como punto de partida
 
        long datos = (restante < capacidad) ? restante : capacidad; //determinar la cantidad de bytes que ocupará el bloque actual
 
        marcarBloque(disco, actual, archivo->idArchivo, DATOS, datos + TAM_PUNTERO);
 
        if (anterior == -1) {
            primero = actual; // primer bloque de la cadena
        } else {
            disco->bloques[anterior].siguienteBloque = actual; // el bloque anterior apunta a este
        }
 
        anterior = actual;
        restante -= datos;
    }
 
    archivo->bloqueInicial = primero;
    archivo->cantidadBloquesDatos = n;
    archivo->cantidadBloquesIndice = 0;
    archivo->cantidadBloquesAsignados = n;
 
    return ASIG_OK;
}

//Función que se encarga de asignar bloques de manera indexada, primero reserva el bloque índice y luego los bloques de datos 
ResultadoAsignacion asignarIndexada(Disco *disco, Archivo *archivo, long tamBloque, BloquesNecesarios necesarios) {
 
    int cantidadDatos = (int) necesarios.datos; //cantidad de bloques de datos necesarios
    int cantidadIndices = (int) necesarios.indice; //cantidad de bloques índice necesarios
    int referenciasPorIndice = (int) (tamBloque / TAM_PUNTERO - 1); //cantidad de referencias que caben en un bloque índice, se le aparta el espacio de una referencia para el puntero al siguiente bloque índice
    long restante = archivo->tamArchivo;
    int cursorIndices = 0; //posición del cursor para buscar bloques libres para los bloques índice
    int cursorDatos = 0; //posición del cursor para buscar bloques libres para los bloques de datos
    int primero = -1; //guarda la posición del primer bloque índice de la cadena
    int anterior = -1; //guarda la posición del bloque índice anterior para poder encadenarlos
 
    //se reservan los bloques indice y se encadenan
    for (int i = 0; i < cantidadIndices; i++) {
 
        int actual = tomarBloqueLibre(disco, &cursorIndices);
 
        marcarBloque(disco, actual, archivo->idArchivo, INDICE, 0);
 
        if (anterior == -1) {
            primero = actual; // primer bloque indice: es el bloque inicial del archivo
        } else {
            disco->bloques[anterior].siguienteBloque = actual;
        }
 
        anterior = actual;
    }
 
    //se recorre la cadena de bloques indice y a cada uno se le asignan sus bloques de datos
    int datosPendientes = cantidadDatos;
    int indice = primero;
 
    while (indice != -1) {
 
        Bloque *bloqueIndice = &disco->bloques[indice];
 
        int cantidad = (datosPendientes < referenciasPorIndice) ? datosPendientes : referenciasPorIndice;
 
        bloqueIndice->referencias = malloc((size_t) cantidad * sizeof(int));
 
        if (bloqueIndice->referencias == NULL) {
            fprintf(stderr, "Error: no se pudo reservar memoria para un bloque indice.\n");
            exit(EXIT_FAILURE);
        }
 
        bloqueIndice->cantidadReferencias = cantidad;
 
        for (int j = 0; j < cantidad; j++) {
 
            int posicion = tomarBloqueLibre(disco, &cursorDatos);
 
            long usados = (restante < tamBloque) ? restante : tamBloque;
 
            marcarBloque(disco, posicion, archivo->idArchivo, DATOS, usados);
 
            bloqueIndice->referencias[j] = posicion;
 
            restante -= usados;
        }
 
        bloqueIndice->bytesUtilizados = (long) (cantidad + 1) * TAM_PUNTERO;
 
        datosPendientes -= cantidad;
 
        indice = bloqueIndice->siguienteBloque;
    }
 
    archivo->bloqueInicial = primero;
    archivo->cantidadBloquesDatos = cantidadDatos;
    archivo->cantidadBloquesIndice = cantidadIndices;
    archivo->cantidadBloquesAsignados = cantidadDatos + cantidadIndices;
 
    return ASIG_OK;
}




//Función general que se encarga de asignar un archivo al disco en función del tipo de asignación que se elegió en la configuración inicial
ResultadoAsignacion asignarArchivo(Disco *disco, Archivo *archivo, const Configuracion *config) {
 
    BloquesNecesarios necesarios = calcularBloquesNecesarios(config, archivo->tamArchivo); //calcula cantidad de bloques necesarios 
 
    // fallo por falta de espacio: no alcanzan los bloques libres para datos mas indice, estén donde estén
    if (necesarios.datos + necesarios.indice > disco->bloquesLibres) {//suma los bloques regulares y los de tipo índice
        return ASIG_SIN_ESPACIO;
    }
 
    switch (config->mecanismo) {
 
        case CONTIGUA:
            return asignarContigua(disco, archivo, config->tamBloque, necesarios);
 
        case ENLAZADA:
            return asignarEnlazada(disco, archivo, config->tamBloque, necesarios);
 
        case INDEXADA:
            return asignarIndexada(disco, archivo, config->tamBloque, necesarios);
 
        default:
            fprintf(stderr, "Error: mecanismo de asignacion invalido.\n");
            exit(EXIT_FAILURE);
    }
}

//función para liberar el arreglo de referencias de un bloque índice y restablecer sus atributos a los valores iniciales
static void vaciarBloque(Bloque *bloque) {
 
    free(bloque->referencias);
 
    bloque->referencias = NULL;
    bloque->cantidadReferencias = 0;
    bloque->siguienteBloque = -1;
    bloque->libre = true;
    bloque->tipo = SIN_ASIGNAR;
    bloque->idArchivo = 0;
    bloque->bytesUtilizados = 0;
}

//función específica para liberar los bloques de un archivo cuando la asignación es contigua
void liberarContigua(Disco *disco, const Archivo *archivo) {
 
    int fin = archivo->bloqueInicial + archivo->cantidadBloquesAsignados;
 
    for (int i = archivo->bloqueInicial; i < fin; i++) {
 
        vaciarBloque(&disco->bloques[i]);
    }
 
    disco->bloquesLibres += archivo->cantidadBloquesAsignados;
}

//función específica para liberar los bloques de un archivo cuando la asignación es enlazada
void liberarEnlazada(Disco *disco, const Archivo *archivo) {
 
    int actual = archivo->bloqueInicial;
 
    while (actual != -1) {
 
        int siguiente = disco->bloques[actual].siguienteBloque;
 
        vaciarBloque(&disco->bloques[actual]);
 
        actual = siguiente;
    }
 
    disco->bloquesLibres += archivo->cantidadBloquesAsignados;
}

//función específica para liberar los bloques de un archivo cuando la asignación es indexada
void liberarIndexada(Disco *disco, const Archivo *archivo) {
 
    int indice = archivo->bloqueInicial;
 
    while (indice != -1) {
 
        Bloque *bloqueIndice = &disco->bloques[indice];
 
        for (int j = 0; j < bloqueIndice->cantidadReferencias; j++) {
            vaciarBloque(&disco->bloques[bloqueIndice->referencias[j]]);
        }
 
        int siguiente = bloqueIndice->siguienteBloque; // se lee antes de vaciar el bloque indice
 
        vaciarBloque(bloqueIndice);
 
        indice = siguiente;
    }
 
    disco->bloquesLibres += archivo->cantidadBloquesAsignados;
}


//Función general que libera un archivo en función del tipo de asignación elegida en la configuración inicial
void liberarArchivo(Disco *disco, const Archivo *archivo, const Configuracion *config) {
 
    switch (config->mecanismo) {
 
        case CONTIGUA:
            liberarContigua(disco, archivo);
            break;
 
        case ENLAZADA:
            liberarEnlazada(disco, archivo);
            break;
 
        case INDEXADA:
            liberarIndexada(disco, archivo);
            break;
 
        default:
            fprintf(stderr, "Error: mecanismo de liberacion invalido.\n");
            exit(EXIT_FAILURE);
    }
}

//Con esta función se libera la memoria reservada para el arreglo de bloques del disco y los arreglos de referencias de los bloques índice que sigan asignados al terminar la simulación
void liberarDisco(Disco *disco) {

    // Se liberan los arreglos de referencias de los bloques indice que sigan asignados al terminar la simulacion
    for (int i = 0; i < disco->cantidadBloques; i++) {
        free(disco->bloques[i].referencias);
    }

    // Se libera la memoria reservada para el arreglo de bloques
    free(disco->bloques);

    // Se establece el puntero en NULL para evitar que siga apuntando a una dirección de memoria liberada
    disco->bloques = NULL;

    // Se restablecen los atributos de la estructura Disco
    disco->cantidadBloques = 0;
    disco->bloquesLibres = 0;
}


//Main de ejemplo
int main(void) {

    //ingreso y validación de parámetros
    Configuracion config = ingresarConfiguracion();

    // creación e inicialización del disco lógico
    Disco disco = inicializarDisco(config);

    printf("\n========================================\n");
    printf("         ESTADO INICIAL DEL DISCO\n");
    printf("========================================\n");

    printf("Tamaño del disco: %ld bytes\n", config.tamDisco);

    printf("Tamaño del bloque: %ld bytes\n", config.tamBloque);

    printf("Bloques totales: %d\n", disco.cantidadBloques);

    printf("Bloques libres: %d\n", disco.bloquesLibres);

    printf("Bloques ocupados: %d\n",
           disco.cantidadBloques - disco.bloquesLibres);

    printf("Memoria reservada para el arreglo: %zu bytes\n",
           disco.cantidadBloques * sizeof(Bloque));

    printf("========================================\n");

    // Se libera la memoria utilizada por el disco
    liberarDisco(&disco);

    return 0;
}
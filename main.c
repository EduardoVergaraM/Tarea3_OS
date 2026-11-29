#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <limits.h>
#include <errno.h>
#include <ctype.h>
#include <stdint.h>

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
    }

    // Se retorna el disco inicializado
    return disco;
}

//Con esta función se liberará la memoria reservada para el disco y se restablecerán los atributos de la estructura Disco a sus valores iniciales
void liberarDisco(Disco *disco) {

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
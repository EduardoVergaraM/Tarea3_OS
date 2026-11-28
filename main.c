#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <limits.h>
#include <errno.h>
#include <ctype.h>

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


// ==================================================
// SELECCION DEL MECANISMO DE ASIGNACION
// ==================================================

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


//Main de ejemplo
int main(void) {

    Configuracion config = ingresarConfiguracion();

    printf("\n========================================\n");
    printf("       CONFIGURACION DEL PROGRAMA\n");
    printf("========================================\n");

    printf("Tamaño del disco: %ld bytes\n",
           config.tamDisco);

    printf("Tamaño del bloque: %ld bytes\n",
           config.tamBloque);

    printf("Cantidad de bloques: %d\n",
           config.cantidadBloques);

    printf("Tamaño minimo de archivo: %ld bytes\n",
           config.tamMinArchivo);

    printf("Tamaño maximo de archivo: %ld bytes\n",
           config.tamMaxArchivo);

    printf("Mecanismo de asignacion: ");

    switch (config.mecanismo) {

        case CONTIGUA:
            printf("Contigua\n");
            break;

        case ENLAZADA:
            printf("Enlazada\n");
            break;

        case INDEXADA:
            printf("Indexada\n");
            break;
    }

    printf("========================================\n");

    return 0;
}
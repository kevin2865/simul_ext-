/*
 * simul_ext.c
 *
 * Simulador de un sistema de ficheros tipo ext muy simplificado.
 * Asignatura: Sistemas Operativos 2026-2027
 * Alumnos: [NOMBRE ALUMNO 1] y [NOMBRE ALUMNO 2]
 *
 * La "particion" es el fichero binario particion.bin (100 bloques de 512 bytes):
 *   bloque 0      -> superbloque
 *   bloque 1      -> bytemaps de bloques y de inodos
 *   bloque 2      -> lista de inodos (24 inodos)
 *   bloque 3      -> directorio (20 entradas)
 *   bloques 4..99 -> bloques de datos
 *
 * El programa carga toda la particion en memoria, ejecuta comandos sobre las
 * estructuras en memoria y, despues de cada comando que modifica algo
 * (rename, remove, copy), vuelve a escribir los cambios en particion.bin.
 *
 * Compilar:  gcc -Wall -o simul_ext simul_ext.c
 * Ejecutar:  ./simul_ext        (particion.bin debe estar en el mismo directorio)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

/* ------------------------------------------------------------------------- */
/* Prototipos (los del esqueleto, con algun parametro ajustado)              */
/* ------------------------------------------------------------------------- */
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int  ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
int  BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int  Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
               char *nombreantiguo, char *nombrenuevo);
int  Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              EXT_DATOS *memdatos, char *nombre);
int  Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
            EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
            char *nombre, FILE *fich);
int  Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
            EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
            EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich);
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich);
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich);
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich);
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich);

/* ========================================================================= */
/* MAIN: carga de la particion y bucle de comandos                           */
/* ========================================================================= */
int main()
{
    /* En el esqueleto estaban declarados como "char *x[...]" (arrays de
       punteros). Lo correcto es usar arrays de caracteres. */
    char comando[LONGITUD_COMANDO];
    char orden[LONGITUD_COMANDO];
    char argumento1[LONGITUD_COMANDO];
    char argumento2[LONGITUD_COMANDO];

    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];
    int grabardatos = 0;
    int resultado;
    FILE *fent;

    /* --- 1. Apertura de la particion con control de errores --- */
    /* "r+b": lectura y escritura en binario, sin borrar el contenido. */
    fent = fopen("particion.bin", "r+b");
    if (fent == NULL) {
        printf("ERROR: no se puede abrir el fichero particion.bin\n");
        return 1;
    }

    /* --- 2. Lectura de la particion completa de una sola vez --- */
    /* fread devuelve cuantos bloques ha leido; tienen que ser los 100. */
    if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        printf("ERROR: particion.bin no tiene %d bloques de %d bytes\n",
               MAX_BLOQUES_PARTICION, SIZE_BLOQUE);
        fclose(fent);
        return 1;
    }

    /* --- 3. Reparto de los bloques leidos en sus estructuras --- */
    memcpy(&ext_superblock, &datosfich[0], SIZE_BLOQUE);   /* bloque 0 */
    memcpy(&ext_bytemaps,   &datosfich[1], SIZE_BLOQUE);   /* bloque 1 */
    memcpy(&ext_blq_inodos, &datosfich[2], SIZE_BLOQUE);   /* bloque 2 */
    /* El directorio son 20 entradas de 20 bytes (400 bytes), no un bloque
       entero, asi que solo copiamos lo que cabe en el array. */
    memcpy(directorio,      &datosfich[3], sizeof(directorio));          /* bloque 3 */
    memcpy(memdatos, &datosfich[PRIM_BLOQUE_DATOS], MAX_BLOQUES_DATOS * SIZE_BLOQUE); /* 4..99 */

    /* --- 4. Bucle infinito de tratamiento de comandos --- */
    for (;;) {
        /* Pedimos comandos hasta que llegue uno correcto */
        do {
            printf(">> ");
            fflush(stdout);
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL) {
                /* Fin de la entrada (Ctrl+D): lo tratamos como "salir" */
                strcpy(comando, "salir\n");
                printf("\n");
            }
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        /* Comandos que solo leen: se ejecutan y se vuelve a pedir otro */
        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
            continue;
        }
        if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
            continue;
        }
        if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
            continue;
        }
        if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
            continue;
        }

        /* Comandos que modifican la particion */
        if (strcmp(orden, "rename") == 0) {
            resultado = Renombrar(directorio, &ext_blq_inodos, argumento1, argumento2);
            if (resultado != 0) continue;          /* error: no hay nada que grabar */
        }
        else if (strcmp(orden, "remove") == 0) {
            resultado = Borrar(directorio, &ext_blq_inodos, &ext_bytemaps,
                               &ext_superblock, argumento1, fent);
            if (resultado != 0) continue;
        }
        else if (strcmp(orden, "copy") == 0) {
            resultado = Copiar(directorio, &ext_blq_inodos, &ext_bytemaps,
                               &ext_superblock, memdatos, argumento1, argumento2, fent);
            if (resultado != 0) continue;
            grabardatos = 1;                       /* copy cambia bloques de datos */
        }

        /* Escritura de metadatos tras rename, remove, copy (y salir) */
        Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
        GrabarByteMaps(&ext_bytemaps, fent);
        GrabarSuperBloque(&ext_superblock, fent);
        if (grabardatos)
            GrabarDatos(memdatos, fent);
        grabardatos = 0;

        /* Si el comando es salir ya estan escritos los metadatos:
           faltan los datos y cerrar el fichero */
        if (strcmp(orden, "salir") == 0) {
            GrabarDatos(memdatos, fent);
            fclose(fent);
            return 0;
        }
    }
}

/* ========================================================================= */
/* ComprobarComando: separa la linea en orden + argumentos y valida que el    */
/* comando existe y lleva el numero de argumentos correcto.                   */
/* Devuelve 0 si el comando es valido y 1 si no lo es.                        */
/* ========================================================================= */
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    char sobra[LONGITUD_COMANDO];   /* para detectar argumentos de mas */
    int n;

    orden[0] = '\0';
    argumento1[0] = '\0';
    argumento2[0] = '\0';
    sobra[0] = '\0';

    /* sscanf separa por espacios. n = numero de palabras leidas */
    n = sscanf(strcomando, "%99s %99s %99s %99s", orden, argumento1, argumento2, sobra);

    if (n <= 0)                      /* linea vacia: se vuelve a pedir sin error */
        return 1;

    /* Comandos sin argumentos */
    if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
        strcmp(orden, "dir") == 0  || strcmp(orden, "salir") == 0) {
        if (n == 1) return 0;
        printf("ERROR: el comando %s no lleva argumentos\n", orden);
        return 1;
    }
    /* Comandos con un argumento */
    if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0) {
        if (n == 2) return 0;
        printf("ERROR: uso correcto: %s <fichero>\n", orden);
        return 1;
    }
    /* Comandos con dos argumentos */
    if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0) {
        if (n == 3) return 0;
        printf("ERROR: uso correcto: %s <origen> <destino>\n", orden);
        return 1;
    }

    /* Cualquier otra cosa es un comando desconocido */
    printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
    return 1;
}

/* ========================================================================= */
/* info: muestra los datos del superbloque                                    */
/* ========================================================================= */
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    printf("Bloque %u Bytes\n", psup->s_block_size);
    printf("inodos particion = %u\n", psup->s_inodes_count);
    printf("inodos libres = %u\n", psup->s_free_inodes_count);
    printf("Bloques particion = %u\n", psup->s_blocks_count);
    printf("Bloques libres = %u\n", psup->s_free_blocks_count);
    printf("Primer bloque de datos = %u\n", psup->s_first_data_block);
}

/* ========================================================================= */
/* bytemaps: bytemap de inodos completo y los 25 primeros bytes del de bloques */
/* ========================================================================= */
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps)
{
    int i;

    printf("Inodos :");
    for (i = 0; i < MAX_INODOS; i++)
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    printf("\n");

    printf("Bloques [0-25] :");
    for (i = 0; i < 25; i++)
        printf("%d ", ext_bytemaps->bmap_bloques[i]);
    printf("\n");
}

/* ========================================================================= */
/* BuscaFich: busca un nombre en el directorio.                              */
/* Devuelve la posicion de la entrada (0..19) o -1 si no existe.             */
/* Solo se miran entradas ocupadas (inodo distinto de FFFFH), porque las      */
/* entradas vacias pueden tener basura en el nombre.                          */
/* ========================================================================= */
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre)
{
    int i;
    (void)inodos;   /* no hace falta para buscar, se mantiene por el esqueleto */

    for (i = 0; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo != NULL_INODO &&
            strcmp(directorio[i].dir_nfich, nombre) == 0)   /* case sensitive */
            return i;
    }
    return -1;
}

/* ========================================================================= */
/* dir: lista los ficheros (menos ".") con tamano, inodo y bloques            */
/* ========================================================================= */
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    int i, j;
    unsigned short ninodo;
    EXT_SIMPLE_INODE *inodo;

    /* Empezamos en 1 para saltar la entrada 0, que es "." (inodo 2) */
    for (i = 1; i < MAX_FICHEROS; i++) {
        ninodo = directorio[i].dir_inodo;
        if (ninodo == NULL_INODO)        /* entrada vacia */
            continue;

        inodo = &inodos->blq_inodos[ninodo];
        printf("%s\ttamano:%u\tinodo:%u bloques:",
               directorio[i].dir_nfich, inodo->size_fichero, ninodo);
        for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
            if (inodo->i_nbloque[j] != NULL_BLOQUE)
                printf(" %u", inodo->i_nbloque[j]);
        }
        printf("\n");
    }
}

/* ========================================================================= */
/* rename: cambia el nombre en la entrada del directorio.                     */
/* No toca inodos ni bloques. Devuelve 0 si va bien, -1 si hay error.         */
/* ========================================================================= */
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo)
{
    int pos;

    pos = BuscaFich(directorio, inodos, nombreantiguo);
    if (pos == -1) {
        printf("ERROR: fichero %s no encontrado\n", nombreantiguo);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombrenuevo) != -1) {
        printf("ERROR: el fichero %s ya existe\n", nombrenuevo);
        return -1;
    }
    /* El nombre cabe en LEN_NFICH-1 caracteres + '\0' */
    if (strlen(nombrenuevo) >= LEN_NFICH) {
        printf("ERROR: el nombre %s es demasiado largo (max %d caracteres)\n",
               nombrenuevo, LEN_NFICH - 1);
        return -1;
    }

    strcpy(directorio[pos].dir_nfich, nombrenuevo);
    return 0;
}

/* ========================================================================= */
/* imprimir: muestra el contenido del fichero como texto.                     */
/* Se concatenan los bloques en el orden del inodo en un buffer, se pone un   */
/* '\0' al final del tamano util y se imprime con puts.                       */
/* ========================================================================= */
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre)
{
    /* Un fichero ocupa como mucho 7 bloques; +1 para el '\0' final */
    unsigned char texto[MAX_NUMS_BLOQUE_INODO * SIZE_BLOQUE + 1];
    EXT_SIMPLE_INODE *inodo;
    unsigned short nbloque;
    unsigned int tam;
    int pos, i, nbloques = 0;

    pos = BuscaFich(directorio, inodos, nombre);
    if (pos == -1) {
        printf("ERROR: fichero %s no encontrado\n", nombre);
        return -1;
    }

    inodo = &inodos->blq_inodos[directorio[pos].dir_inodo];

    /* Copiamos cada bloque, en orden, a su hueco del buffer */
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        nbloque = inodo->i_nbloque[i];
        if (nbloque == NULL_BLOQUE)
            continue;
        /* i_nbloque guarda el numero ABSOLUTO de bloque (4..99) y memdatos
           empieza en el bloque 4, por eso se resta PRIM_BLOQUE_DATOS */
        memcpy(&texto[nbloques * SIZE_BLOQUE],
               memdatos[nbloque - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
        nbloques++;
    }

    /* Cortamos el texto en el tamano real del fichero */
    tam = inodo->size_fichero;
    if (tam > (unsigned int)(nbloques * SIZE_BLOQUE))
        tam = nbloques * SIZE_BLOQUE;
    texto[tam] = '\0';

    puts((char *)texto);
    return 0;
}

/* ========================================================================= */
/* remove: libera el inodo, sus bloques y la entrada de directorio.           */
/* No se borra el contenido fisico de los bloques.                            */
/* ========================================================================= */
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich)
{
    int pos, i;
    unsigned short ninodo, nbloque;
    EXT_SIMPLE_INODE *inodo;
    (void)fich;   /* la grabacion a disco se hace en main despues del comando */

    pos = BuscaFich(directorio, inodos, nombre);
    if (pos == -1) {
        printf("ERROR: fichero %s no encontrado\n", nombre);
        return -1;
    }

    ninodo = directorio[pos].dir_inodo;
    inodo = &inodos->blq_inodos[ninodo];

    /* 1. Liberar todos los bloques del fichero (sirve para 1 o varios) */
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        nbloque = inodo->i_nbloque[i];
        if (nbloque != NULL_BLOQUE) {
            ext_bytemaps->bmap_bloques[nbloque] = 0;   /* bloque libre */
            ext_superblock->s_free_blocks_count++;
        }
        inodo->i_nbloque[i] = NULL_BLOQUE;             /* puntero a FFFFH */
    }

    /* 2. Liberar el inodo */
    inodo->size_fichero = 0;
    ext_bytemaps->bmap_inodos[ninodo] = 0;
    ext_superblock->s_free_inodes_count++;

    /* 3. Vaciar la entrada del directorio */
    memset(directorio[pos].dir_nfich, 0, LEN_NFICH);
    directorio[pos].dir_inodo = NULL_INODO;

    return 0;
}

/* ========================================================================= */
/* copy: crea un fichero nuevo con el mismo contenido que el origen.          */
/*   1. comprobar origen existe y destino NO existe                           */
/*   2. primera entrada libre del directorio                                  */
/*   3. primer inodo libre -> ocupado, copiar tamano                          */
/*   4. por cada bloque del origen: primer bloque libre, copiar los datos,    */
/*      apuntarlo en el inodo destino y marcarlo ocupado                      */
/*   5. actualizar contadores del superbloque                                 */
/* ========================================================================= */
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich)
{
    int posorigen, posdestino, i, j, nbloques;
    int ninodo_nuevo, bloque_libre;
    EXT_SIMPLE_INODE *origen, *destino;
    (void)fich;   /* la grabacion a disco se hace en main despues del comando */

    /* --- Comprobaciones --- */
    posorigen = BuscaFich(directorio, inodos, nombreorigen);
    if (posorigen == -1) {
        printf("ERROR: fichero %s no encontrado\n", nombreorigen);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombredestino) != -1) {
        printf("ERROR: el fichero %s ya existe\n", nombredestino);
        return -1;
    }
    if (strlen(nombredestino) >= LEN_NFICH) {
        printf("ERROR: el nombre %s es demasiado largo (max %d caracteres)\n",
               nombredestino, LEN_NFICH - 1);
        return -1;
    }

    origen = &inodos->blq_inodos[directorio[posorigen].dir_inodo];

    /* Contamos los bloques del origen para saber si caben en la particion */
    nbloques = 0;
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++)
        if (origen->i_nbloque[i] != NULL_BLOQUE)
            nbloques++;

    /* Primera entrada libre del directorio (la 0 es ".") */
    posdestino = -1;
    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO) {
            posdestino = i;
            break;
        }
    }
    if (posdestino == -1) {
        printf("ERROR: el directorio esta lleno\n");
        return -1;
    }

    /* Primer inodo libre (0, 1 y 2 estan reservados/ocupados) */
    ninodo_nuevo = -1;
    for (i = 0; i < MAX_INODOS; i++) {
        if (ext_bytemaps->bmap_inodos[i] == 0) {
            ninodo_nuevo = i;
            break;
        }
    }
    if (ninodo_nuevo == -1) {
        printf("ERROR: no quedan inodos libres\n");
        return -1;
    }

    if (ext_superblock->s_free_blocks_count < (unsigned int)nbloques) {
        printf("ERROR: no quedan bloques libres suficientes\n");
        return -1;
    }

    /* --- Inodo nuevo: ocupado, mismo tamano y punteros a FFFFH --- */
    ext_bytemaps->bmap_inodos[ninodo_nuevo] = 1;
    ext_superblock->s_free_inodes_count--;
    destino = &inodos->blq_inodos[ninodo_nuevo];
    destino->size_fichero = origen->size_fichero;
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++)
        destino->i_nbloque[i] = NULL_BLOQUE;

    /* --- Copia bloque a bloque, respetando el orden del origen --- */
    j = 0;   /* posicion en la lista de bloques del destino */
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        if (origen->i_nbloque[i] == NULL_BLOQUE)
            continue;

        /* Primer bloque de datos libre en el bytemap (desde el bloque 4) */
        bloque_libre = -1;
        for (int b = PRIM_BLOQUE_DATOS; b < MAX_BLOQUES_PARTICION; b++) {
            if (ext_bytemaps->bmap_bloques[b] == 0) {
                bloque_libre = b;
                break;
            }
        }
        /* No deberia pasar porque ya hemos contado los libres antes */
        if (bloque_libre == -1) {
            printf("ERROR: no quedan bloques libres\n");
            return -1;
        }

        /* Copiar los 512 bytes del bloque origen al bloque libre */
        memcpy(memdatos[bloque_libre - PRIM_BLOQUE_DATOS].dato,
               memdatos[origen->i_nbloque[i] - PRIM_BLOQUE_DATOS].dato,
               SIZE_BLOQUE);

        destino->i_nbloque[j++] = (unsigned short)bloque_libre;
        ext_bytemaps->bmap_bloques[bloque_libre] = 1;
        ext_superblock->s_free_blocks_count--;
    }

    /* --- Entrada nueva en el directorio --- */
    memset(directorio[posdestino].dir_nfich, 0, LEN_NFICH);
    strcpy(directorio[posdestino].dir_nfich, nombredestino);
    directorio[posdestino].dir_inodo = (unsigned short)ninodo_nuevo;

    return 0;
}

/* ========================================================================= */
/* Funciones de grabacion: fseek al bloque correspondiente y fwrite.          */
/* Despues de escribir se hace fflush para que llegue al fichero ya.          */
/* ========================================================================= */
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich)
{
    fseek(fich, 2 * SIZE_BLOQUE, SEEK_SET);                 /* bloque 2: inodos */
    fwrite(inodos, SIZE_BLOQUE, 1, fich);
    fseek(fich, 3 * SIZE_BLOQUE, SEEK_SET);                 /* bloque 3: directorio */
    fwrite(directorio, sizeof(EXT_ENTRADA_DIR), MAX_FICHEROS, fich);
    fflush(fich);
}

void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich)
{
    fseek(fich, 1 * SIZE_BLOQUE, SEEK_SET);                 /* bloque 1 */
    fwrite(ext_bytemaps, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich)
{
    fseek(fich, 0, SEEK_SET);                               /* bloque 0 */
    fwrite(ext_superblock, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

void GrabarDatos(EXT_DATOS *memdatos, FILE *fich)
{
    fseek(fich, PRIM_BLOQUE_DATOS * SIZE_BLOQUE, SEEK_SET); /* bloques 4..99 */
    fwrite(memdatos, SIZE_BLOQUE, MAX_BLOQUES_DATOS, fich);
    fflush(fich);
}

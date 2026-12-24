/*
 * simul_ext.c
 *
 * Simulador de un sistema de ficheros tipo ext muy simplificado.
 * Sistemas Operativos 2026-2027 - Proyecto.
 * Alumno: Kevin Vladimir Estrada Ocampo (INSO2B)
 *
 * El programa carga en memoria el fichero binario particion.bin (100 bloques
 * de 512 bytes) y entra en un bucle de lectura de comandos:
 *
 *   info                      -> muestra el superbloque
 *   bytemaps                  -> muestra el bytemap de inodos y los 25 primeros
 *                                elementos del bytemap de bloques
 *   dir                       -> lista los ficheros del directorio
 *   rename <origen> <destino> -> cambia el nombre de un fichero
 *   imprimir <fichero>        -> muestra el contenido de un fichero
 *   remove <fichero>          -> borra un fichero
 *   copy <origen> <destino>   -> copia un fichero
 *   salir                     -> guarda todo en particion.bin y termina
 *
 * Organizacion de la particion:
 *   bloque 0 -> superbloque
 *   bloque 1 -> bytemaps (bloques e inodos)
 *   bloque 2 -> lista de inodos
 *   bloque 3 -> directorio
 *   bloques 4..99 -> datos
 *
 * Compilar:  gcc -Wall -o simul_ext simul_ext.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100
#define NOMBRE_PARTICION "particion.bin"

/* Prototipos (los del esqueleto proporcionado) */
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich);
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich);
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich);
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich);
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich);

/* Funcion auxiliar: escribe 'n' bloques desde 'buf' a partir del bloque 'bloque' */
static void GrabarBloques(const void *buf, int bloque, int n, FILE *fich);

int main(void)
{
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
    FILE *fent;

    /* Apertura de la particion en modo lectura/escritura binaria */
    fent = fopen(NOMBRE_PARTICION, "r+b");
    if (fent == NULL) {
        perror("ERROR: no se puede abrir " NOMBRE_PARTICION);
        return 1;
    }

    /* Lectura del fichero completo de una sola vez */
    if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        fprintf(stderr, "ERROR: %s no tiene %d bloques de %d bytes\n",
                NOMBRE_PARTICION, MAX_BLOQUES_PARTICION, SIZE_BLOQUE);
        fclose(fent);
        return 1;
    }

    /* Reparto de los bloques leidos en las estructuras correspondientes */
    memcpy(&ext_superblock, &datosfich[0], SIZE_BLOQUE);
    memcpy(&ext_bytemaps, &datosfich[1], SIZE_BLOQUE);
    memcpy(&ext_blq_inodos, &datosfich[2], SIZE_BLOQUE);
    memcpy(directorio, &datosfich[3], sizeof(directorio));
    memcpy(memdatos, &datosfich[PRIM_BLOQUE_DATOS], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    if (ext_superblock.s_block_size != SIZE_BLOQUE) {
        fprintf(stderr, "ERROR: tamaño de bloque %u no soportado\n",
                ext_superblock.s_block_size);
        fclose(fent);
        return 1;
    }

    /* Bucle de tratamiento de comandos */
    for (;;) {
        do {
            printf(">> ");
            fflush(stdout);
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL) {
                /* Fin de la entrada (Ctrl+D): se actua como "salir" */
                strcpy(comando, "salir");
                printf("\n");
            }
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
            continue;
        }
        else if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
            continue;
        }
        else if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
            continue;
        }
        else if (strcmp(orden, "rename") == 0) {
            if (Renombrar(directorio, &ext_blq_inodos, argumento1, argumento2) != 0)
                continue;
        }
        else if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
            continue;
        }
        else if (strcmp(orden, "remove") == 0) {
            if (Borrar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                       argumento1, fent) != 0)
                continue;
        }
        else if (strcmp(orden, "copy") == 0) {
            if (Copiar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                       memdatos, argumento1, argumento2, fent) != 0)
                continue;
            grabardatos = 1;   /* la copia modifica bloques de datos */
        }
        else if (strcmp(orden, "salir") != 0) {
            /* ComprobarComando ya filtra los comandos desconocidos */
            continue;
        }

        /* Escritura de metadatos en comandos rename, remove, copy y salir */
        Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
        GrabarByteMaps(&ext_bytemaps, fent);
        GrabarSuperBloque(&ext_superblock, fent);
        if (grabardatos)
            GrabarDatos(memdatos, fent);
        grabardatos = 0;

        /* Si el comando es salir ya se han escrito los metadatos:
           faltan los datos y cerrar el fichero */
        if (strcmp(orden, "salir") == 0) {
            GrabarDatos(memdatos, fent);
            fclose(fent);
            return 0;
        }
    }
}

/*
 * Separa la linea leida en orden y hasta dos argumentos y comprueba que la
 * orden existe y lleva el numero de argumentos correcto.
 * Devuelve 0 si el comando es valido y -1 en caso contrario.
 */
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    char extra[LONGITUD_COMANDO];
    int n, i, c;

    /* Si la linea no cabe en el buffer se descarta entera: si no, el trozo
       que sobra se leeria despues como si fuera otro comando */
    if (strlen(strcomando) == LONGITUD_COMANDO - 1 &&
        strcomando[LONGITUD_COMANDO - 2] != '\n') {
        while ((c = getchar()) != '\n' && c != EOF)
            ;
        printf("ERROR: comando demasiado largo\n");
        return -1;
    }

    orden[0] = argumento1[0] = argumento2[0] = extra[0] = '\0';
    n = sscanf(strcomando, "%99s %99s %99s %99s", orden, argumento1, argumento2, extra);
    if (n <= 0)
        return -1;          /* linea vacia: se vuelve a mostrar el prompt */

    /* Las ordenes no distinguen mayusculas (en el enunciado aparece "Copy") */
    for (i = 0; orden[i] != '\0'; i++)
        orden[i] = (char)tolower((unsigned char)orden[i]);

    if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
        strcmp(orden, "dir") == 0 || strcmp(orden, "salir") == 0) {
        if (n != 1) {
            printf("ERROR: el comando %s no lleva argumentos\n", orden);
            return -1;
        }
        return 0;
    }
    if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0) {
        if (n != 2) {
            printf("ERROR: uso: %s <fichero>\n", orden);
            return -1;
        }
        return 0;
    }
    if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0) {
        if (n != 3) {
            printf("ERROR: uso: %s <origen> <destino>\n", orden);
            return -1;
        }
        if (strlen(argumento2) >= LEN_NFICH) {
            printf("ERROR: el nombre %s supera los %d caracteres\n",
                   argumento2, LEN_NFICH - 1);
            return -1;
        }
        return 0;
    }

    printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
    return -1;
}

/* Comando info: muestra los datos del superbloque */
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    printf("Bloque %u Bytes\n", psup->s_block_size);
    printf("inodos particion = %u\n", psup->s_inodes_count);
    printf("inodos libres = %u\n", psup->s_free_inodes_count);
    printf("Bloques particion = %u\n", psup->s_blocks_count);
    printf("Bloques libres = %u\n", psup->s_free_blocks_count);
    printf("Primer bloque de datos = %u\n", psup->s_first_data_block);
}

/* Comando bytemaps: bytemap de inodos completo y 25 primeros bloques */
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps)
{
    int i;

    printf("Inodos :");
    for (i = 0; i < MAX_INODOS; i++)
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    printf("\nBloques [0-25] :");
    for (i = 0; i < 25; i++)
        printf("%d ", ext_bytemaps->bmap_bloques[i]);
    printf("\n");
}

/*
 * Busca un fichero por nombre (distingue mayusculas) en el directorio.
 * Devuelve el indice de la entrada del directorio o -1 si no existe.
 * Se salta la entrada 0 ('.') que corresponde al propio directorio.
 */
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre)
{
    int i;
    (void)inodos;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo != NULL_INODO &&
            strncmp(directorio[i].dir_nfich, nombre, LEN_NFICH) == 0)
            return i;
    }
    return -1;
}

/* Comando dir: nombre, tamaño, inodo y bloques de cada fichero */
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    int i, j;
    EXT_SIMPLE_INODE *ino;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO ||
            directorio[i].dir_inodo >= MAX_INODOS)
            continue;
        ino = &inodos->blq_inodos[directorio[i].dir_inodo];
        printf("%-16.16s tamaño:%-8u inodo:%u bloques:",
               directorio[i].dir_nfich, ino->size_fichero, directorio[i].dir_inodo);
        for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
            if (ino->i_nbloque[j] != NULL_BLOQUE)
                printf(" %u", ino->i_nbloque[j]);
        }
        printf("\n");
    }
}

/* Comando rename: solo cambia el nombre en la entrada del directorio */
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo)
{
    int entrada;

    entrada = BuscaFich(directorio, inodos, nombreantiguo);
    if (entrada < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombreantiguo);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombrenuevo) >= 0) {
        printf("ERROR: El fichero %s ya existe\n", nombrenuevo);
        return -1;
    }
    memset(directorio[entrada].dir_nfich, 0, LEN_NFICH);
    strncpy(directorio[entrada].dir_nfich, nombrenuevo, LEN_NFICH - 1);
    return 0;
}

/*
 * Comando imprimir: concatena en memoria los bloques del fichero en el
 * orden indicado por el inodo, termina el texto con '\0' y lo imprime.
 */
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre)
{
    EXT_DATOS texto[MAX_NUMS_BLOQUE_INODO + 1];
    EXT_SIMPLE_INODE *ino;
    int entrada, j, nbloques = 0;
    unsigned int tam;

    entrada = BuscaFich(directorio, inodos, nombre);
    if (entrada < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    ino = &inodos->blq_inodos[directorio[entrada].dir_inodo];

    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        unsigned short b = ino->i_nbloque[j];
        if (b == NULL_BLOQUE)
            continue;
        if (b < PRIM_BLOQUE_DATOS || b >= MAX_BLOQUES_PARTICION) {
            printf("ERROR: bloque %u fuera de rango\n", b);
            return -1;
        }
        /* memdatos[0] es el bloque fisico PRIM_BLOQUE_DATOS */
        memcpy(&texto[nbloques], &memdatos[b - PRIM_BLOQUE_DATOS], SIZE_BLOQUE);
        nbloques++;
    }

    /* El tamaño util es el del inodo (nunca mayor que los bloques copiados) */
    tam = ino->size_fichero;
    if (tam > (unsigned int)(nbloques * SIZE_BLOQUE))
        tam = nbloques * SIZE_BLOQUE;
    ((unsigned char *)texto)[tam] = '\0';

    puts((char *)texto);
    return 0;
}

/*
 * Comando remove: libera inodo y bloques en los bytemaps, pone tamaño 0 y
 * punteros a FFFFH en el inodo, vacia la entrada del directorio y actualiza
 * los contadores del superbloque. No se borran los datos de los bloques.
 */
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich)
{
    int entrada, j;
    unsigned short ninodo;
    EXT_SIMPLE_INODE *ino;
    (void)fich;   /* la escritura en disco la hace main tras el comando */

    entrada = BuscaFich(directorio, inodos, nombre);
    if (entrada < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    ninodo = directorio[entrada].dir_inodo;
    ino = &inodos->blq_inodos[ninodo];

    /* Liberar los bloques de datos */
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        unsigned short b = ino->i_nbloque[j];
        if (b != NULL_BLOQUE && b < MAX_BLOQUES_PARTICION &&
            ext_bytemaps->bmap_bloques[b] == 1) {
            ext_bytemaps->bmap_bloques[b] = 0;
            ext_superblock->s_free_blocks_count++;
        }
        ino->i_nbloque[j] = NULL_BLOQUE;
    }

    /* Liberar el inodo */
    ino->size_fichero = 0;
    if (ext_bytemaps->bmap_inodos[ninodo] == 1) {
        ext_bytemaps->bmap_inodos[ninodo] = 0;
        ext_superblock->s_free_inodes_count++;
    }

    /* Vaciar la entrada del directorio */
    memset(directorio[entrada].dir_nfich, 0, LEN_NFICH);
    directorio[entrada].dir_inodo = NULL_INODO;
    return 0;
}

/*
 * Comando copy: crea un fichero nuevo con el mismo contenido que el origen.
 * 1. Comprueba que el origen existe y el destino no.
 * 2. Busca una entrada libre del directorio, el primer inodo libre y los
 *    bloques libres necesarios (se comprueba antes de modificar nada).
 * 3. Copia tamaño, copia cada bloque en el primer bloque libre, marca
 *    todo como ocupado y actualiza el superbloque.
 */
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich)
{
    int eorigen, edestino, ninodo, j, b, necesarios = 0, libres = 0;
    EXT_SIMPLE_INODE *iorig, *idest;
    (void)fich;   /* la escritura en disco la hace main tras el comando */

    eorigen = BuscaFich(directorio, inodos, nombreorigen);
    if (eorigen < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombreorigen);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombredestino) >= 0) {
        printf("ERROR: El fichero %s ya existe\n", nombredestino);
        return -1;
    }

    /* Primera vacante del directorio */
    for (edestino = 1; edestino < MAX_FICHEROS; edestino++)
        if (directorio[edestino].dir_inodo == NULL_INODO)
            break;
    if (edestino == MAX_FICHEROS) {
        printf("ERROR: El directorio esta lleno\n");
        return -1;
    }

    /* Primer inodo libre (0 y 1 reservados, 2 es el directorio) */
    for (ninodo = 3; ninodo < MAX_INODOS; ninodo++)
        if (ext_bytemaps->bmap_inodos[ninodo] == 0)
            break;
    if (ninodo == MAX_INODOS) {
        printf("ERROR: No quedan inodos libres\n");
        return -1;
    }

    /* Comprobar que hay bloques libres suficientes */
    iorig = &inodos->blq_inodos[directorio[eorigen].dir_inodo];
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
        if (iorig->i_nbloque[j] != NULL_BLOQUE)
            necesarios++;
    for (b = PRIM_BLOQUE_DATOS; b < MAX_BLOQUES_PARTICION; b++)
        if (ext_bytemaps->bmap_bloques[b] == 0)
            libres++;
    if (libres < necesarios) {
        printf("ERROR: No hay bloques libres suficientes\n");
        return -1;
    }

    /* Inodo destino: se copia el tamaño y se marca ocupado */
    idest = &inodos->blq_inodos[ninodo];
    idest->size_fichero = iorig->size_fichero;
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
        idest->i_nbloque[j] = NULL_BLOQUE;
    ext_bytemaps->bmap_inodos[ninodo] = 1;
    ext_superblock->s_free_inodes_count--;

    /* Copia bloque a bloque, respetando el orden del origen */
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        if (iorig->i_nbloque[j] == NULL_BLOQUE)
            continue;
        for (b = PRIM_BLOQUE_DATOS; b < MAX_BLOQUES_PARTICION; b++)
            if (ext_bytemaps->bmap_bloques[b] == 0)
                break;
        idest->i_nbloque[j] = (unsigned short)b;
        memcpy(&memdatos[b - PRIM_BLOQUE_DATOS],
               &memdatos[iorig->i_nbloque[j] - PRIM_BLOQUE_DATOS], SIZE_BLOQUE);
        ext_bytemaps->bmap_bloques[b] = 1;
        ext_superblock->s_free_blocks_count--;
    }

    /* Entrada del directorio para el nuevo fichero */
    memset(directorio[edestino].dir_nfich, 0, LEN_NFICH);
    strncpy(directorio[edestino].dir_nfich, nombredestino, LEN_NFICH - 1);
    directorio[edestino].dir_inodo = (unsigned short)ninodo;
    return 0;
}

/* Escribe n bloques en la posicion del bloque indicado y vacia el buffer */
static void GrabarBloques(const void *buf, int bloque, int n, FILE *fich)
{
    if (fseek(fich, (long)bloque * SIZE_BLOQUE, SEEK_SET) != 0 ||
        fwrite(buf, SIZE_BLOQUE, n, fich) != (size_t)n)
        perror("ERROR al escribir en " NOMBRE_PARTICION);
    fflush(fich);
}

/* Graba la lista de inodos (bloque 2) y el directorio (bloque 3) */
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich)
{
    EXT_DATOS bloquedir;

    GrabarBloques(inodos, 2, 1, fich);
    memset(&bloquedir, 0, sizeof(bloquedir));
    memcpy(&bloquedir, directorio, MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR));
    GrabarBloques(&bloquedir, 3, 1, fich);
}

/* Graba los bytemaps (bloque 1) */
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich)
{
    GrabarBloques(ext_bytemaps, 1, 1, fich);
}

/* Graba el superbloque (bloque 0) */
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich)
{
    GrabarBloques(ext_superblock, 0, 1, fich);
}

/* Graba los bloques de datos (bloques 4 a 99) */
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich)
{
    GrabarBloques(memdatos, PRIM_BLOQUE_DATOS, MAX_BLOQUES_DATOS, fich);
}

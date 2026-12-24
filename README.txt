Proyecto de Sistemas Operativos 2026-2027 - simul_ext

Alumno:
  - Kevin Vladimir Estrada Ocampo (INSO2B)

Es un simulador de un sistema de ficheros tipo ext pero muy simplificado.
En vez de usar una particion de verdad trabaja sobre particion.bin
(100 bloques de 512 bytes). El programa lo carga entero en memoria y luego
te deja meter comandos con el prompt >>.

Ficheros que hay:
  simul_ext.c   - el codigo del simulador
  cabeceras.h   - las estructuras (venia con el enunciado)
  particion.bin - la particion de prueba (tambien venia con el enunciado)
  video.txt     - el enlace al video explicando el programa
  memoria.pdf   - la memoria con la tabla de evaluacion

Como compilarlo y ejecutarlo:
  gcc -Wall -o simul_ext simul_ext.c
  ./simul_ext

Comandos:
  info                      -> datos del superbloque
  bytemaps                  -> bytemap de inodos y los 25 primeros bloques
  dir                       -> lista los ficheros
  rename <origen> <destino> -> cambia el nombre
  imprimir <fichero>        -> saca el contenido por pantalla
  remove <fichero>          -> borra el fichero
  copy <origen> <destino>   -> copia el fichero
  salir                     -> guarda todo en particion.bin y sale

OJO: el programa va modificando particion.bin, asi que si quieres
probarlo desde cero usa una copia limpia.

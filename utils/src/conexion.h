#ifndef CONEXION_H_
#define CONEXION_H_

#include <sys/socket.h>
#include <commons/log.h>

int iniciar_servidor(char* puerto);
int esperar_cliente(int socket_servidor);
int recibir_operacion(int socket_cliente);
int crear_conexion(char *ip, char* puerto);
void liberar_conexion(int socket_cliente);

#endif
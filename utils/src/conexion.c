#include "conexion.h"
#include <commons/log.h>	// Para t_log
#include <commons/config.h> // Para t_config
#include <netdb.h>			// Para getaddrinfo, struct addrinfo
#include <string.h>			// Para memset
#include <stdlib.h>			// Para exit
#include <unistd.h>			// Para close
#include <errno.h>

// Utils referidas a la conexion entre módulos

// Conexiones Servidor

int iniciar_servidor(char* puerto)
{
    int socket_servidor;
    int err;
    struct addrinfo hints, *servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    err = getaddrinfo(NULL, puerto, &hints, &servinfo);
    
    if (err != 0) {
        return -1;
    }

    socket_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &(int){1}, sizeof(int));

    if (bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen) == -1) {
        freeaddrinfo(servinfo);
        return -1;
    }

    listen(socket_servidor, SOMAXCONN);
    freeaddrinfo(servinfo);
    
    return socket_servidor;
}

int esperar_cliente(int socket_servidor)
{
	int socket_cliente = accept(socket_servidor, NULL, NULL);

	return socket_cliente;
}

int recibir_operacion(int socket_cliente)
{
	int cod_op;
	if(recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) > 0)
		return cod_op;
	else
	{
		close(socket_cliente);
		return -1;
	}
}

// Conexiones Cliente

int crear_conexion(char *ip, char* puerto)
{
    struct addrinfo hints;
    struct addrinfo *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    int err = getaddrinfo(ip, puerto, &hints, &server_info);
    if (err != 0) {
        return -1;
    }

    int socket_cliente = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);
    
    if (socket_cliente == -1) {
        freeaddrinfo(server_info);
        return -1;
    }

    if (connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) == -1) {
        freeaddrinfo(server_info);
        close(socket_cliente);
        return -1;
    }

    freeaddrinfo(server_info);

    return socket_cliente;
}

void liberar_conexion(int socket_cliente)
{
	close(socket_cliente);
}
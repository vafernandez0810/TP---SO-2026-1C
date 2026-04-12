
#include "conexion.h"

int crearConexion(char *ip, char* puerto,t_log* logger){
    int socket = crear_conexion(ip, puerto);
    if(socket ==-1){
        log_debug(logger, "Error al conectar");
        int count= 0;
        while (count <=3 || socket != -1 )
        {
           socket = crear_conexion(ip, puerto);
           if(socket != -1) break; //validacion extra por si no rompe el ciclo cuano encuentra una conexion 
           log_debug(logger, "Error al conectar");
           sleep(2);
           count++;
        }
        
    }
    return socket;
}
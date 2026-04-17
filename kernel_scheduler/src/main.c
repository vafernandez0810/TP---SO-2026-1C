#include <commons/string.h>
#include <commons/config.h>
#include "utils.h"


int main(int argc, char* argv[]) {
   
    t_config* config =  config_create(argv[1]);
    char *logLevel = config_get_string_value(config, "LOG_LEVEL");
    char *puertoEscucha = config_get_string_value(config, "PUERTO_ESCUCHA");

    t_log* logger = log_create("kernel_scheduler.log", "KERNEL_SCHEDULER", true, logLevelFromString(logLevel));


    log_info(logger,"Inicio el logger");

    int socket_servidor = iniciar_servidor(puertoEscucha);
    log_info(logger,"Inicio el Servidor");
    
    int socket_cliente = esperar_cliente(socket_servidor);
    log_info(logger,"Se conecto un cliente");

    
    while(1){

        t_list* paquete = recibir_paquete(socket_cliente);

        if (paquete == NULL) {
            log_error(logger, "El cliente se desconectó feo. Saliendo...");
            break; 
        }

        int codOp = *(int*)list_get(paquete, 0);

        switch(codOp){

            case IO_HANDSHAKE:

                log_info(logger, "IO Conectado");

                t_paquete* respuestaIO = crear_paquete(IO_RESPUESTA);
                char* msj_respuesta = "Todo listo desconectate king";
                agregar_a_paquete(respuestaIO, msj_respuesta,strlen(msj_respuesta) + 1);
                enviar_paquete(respuestaIO, socket_cliente);

                log_info(logger, "Le digo al IO que se las tome ");

                eliminar_paquete(respuestaIO);
                break;

            default:
                log_warning(logger, "Ese quien es? Recibí el código: %d, nadie lo conoce a ese", codOp);
        }

        list_destroy_and_destroy_elements(paquete, free);
    }

    return 0;
}

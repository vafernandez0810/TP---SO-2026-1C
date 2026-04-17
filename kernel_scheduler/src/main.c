#include <commons/string.h>
#include <commons/config.h>
#include "utils.h"


int main(int argc, char* argv[]) {
   
    t_config* config =  config_create(argv[1]);
    char *logLevel = config_get_string_value(config, "LOG_LEVEL");
    char *puertoEscucha = config_get_string_value(config, "PUERTO_ESCUCHA");

    t_log* logger = log_create("kernel_scheduler.log", "KERNEL_SCHEDULER", true, logLevelFromString(logLevel));


    int socket_servidor = iniciar_servidor(puertoEscucha);
    int socket_cliente = esperar_cliente(socket_servidor);
    log_info(logger,"Recontra logeado eso padre");

    while(1){

        t_list* paquete = recibir_paquete(socket_cliente);
        char* codOp = list_get(paquete, 0);

        switch(*codOp){

            case 2:
                    log_info(logger,"Recontra logeado eso padre");
                    list_destroy_and_destroy_elements(paquete, free);
                    break;

            default:
                log_info(logger, "Ese quien es ? No lo conozco, alto raro");
        }
    }


    log_info(logger, "Todo ok, por ahora...");
    return 0;
}

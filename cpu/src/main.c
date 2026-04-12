#include <commons/config.h>

#include "./utils/utils.h"
int main(int argc, char* argv[]) {

    validarArgumentos(argv);

    t_config* config =  config_create(argv[1]);
    char *logLevel = config_get_string_value(config, "LOG_LEVEL");
    char buffer[50] = "Cpu_";
    strcat(buffer, argv[2]);
    strcat(buffer, "_log.log");
    t_log* logger =crearLog(buffer, "CPU" ,logLevelFromString(logLevel));

    log_debug(logger, "CPU INICIANDO...");
    //conexion con el kernel



    // log_debug(logger, sizeof(argv));



    

    return 0;
}

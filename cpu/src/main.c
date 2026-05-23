#include <commons/config.h>
#include "cpu.h"





int main(int argc, char* argv[]) {
        // ── 1. Conexiones (secuencial) ────────────────────

    t_cpu* cpu = inicializarCpu(argc, argv);
    verificar_cpu(cpu);

    iniciarlizarConexionScheduler(cpu);
    iniciarlizarConexionesKernelMemory(cpu);
    iniciarlizarConexionesMemory(cpu);



    // ── 4. Lanzar hilos ───────────────────────────────

    pthread_t  hilo_instrucciones;
    pthread_t interrupciones;
    //fetch
    int t_error_instruccion = pthread_create(&hilo_instrucciones, NULL, hiloAtenderInstruccion, cpu);


    //hilo de interrupcion
     int t_error_interrupcion = pthread_create(&interrupciones, NULL, hiloAtenderInterrupcion, cpu);


    log_info(cpu->logger, "CPU finalizada");

    // el main se queda acá hasta que ambos hilos terminen
    pthread_join(hilo_instrucciones, NULL);
    pthread_join(interrupciones,     NULL);


    return 0;
}


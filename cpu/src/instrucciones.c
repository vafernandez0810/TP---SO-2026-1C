#include "cpu.h"

uint8_t * getRegistro (t_cpu* cpu, char* registro){
    if(strcmp(registro, "AX") == 0) return &cpu->contexto->reg->AX;
    if(strcmp(registro, "BX") == 0) return &cpu->contexto->reg->BX;
    if(strcmp(registro, "CX") == 0) return &cpu->contexto->reg->CX;
    if(strcmp(registro, "DX") == 0) return &cpu->contexto->reg->DX;
}

uint32_t * getRegistroExtendidos  (t_cpu* cpu, char* registro){
    if(strcmp(registro, "EAX") == 0) return &cpu->contexto->reg->EAX;
    if(strcmp(registro, "EBX") == 0) return &cpu->contexto->reg->EBX;
    if(strcmp(registro, "ECX") == 0) return &cpu->contexto->reg->ECX;
    if(strcmp(registro, "EDX") == 0) return &cpu->contexto->reg->EDX;
    if(strcmp(registro, "EDX") == 0) return &cpu->contexto->reg->SI;
    if(strcmp(registro, "EDX") == 0) return &cpu->contexto->reg->DI;


}
// ─────────────────────────────────────────────────────────────────────────────
// HELPER — resuelve el valor de un registro por nombre
// ─────────────────────────────────────────────────────────────────────────────
static uint32_t resolver_registro(Registros* reg, const char* nombre) {
    if (strcmp(nombre, "AX")  == 0) return (uint32_t)reg->AX;
    if (strcmp(nombre, "BX")  == 0) return (uint32_t)reg->BX;
    if (strcmp(nombre, "CX")  == 0) return (uint32_t)reg->CX;
    if (strcmp(nombre, "DX")  == 0) return (uint32_t)reg->DX;
    if (strcmp(nombre, "EAX") == 0) return reg->EAX;
    if (strcmp(nombre, "EBX") == 0) return reg->EBX;
    if (strcmp(nombre, "ECX") == 0) return reg->ECX;
    if (strcmp(nombre, "EDX") == 0) return reg->EDX;
    if (strcmp(nombre, "SI")  == 0) return reg->SI;
    if (strcmp(nombre, "DI")  == 0) return reg->DI;
    return 0;
}


void op_noop(t_cpu* cpu, Intruction* instruccion){
    cpu->contexto->reg->pc;
}


void op_set(t_cpu* cpu, Intruction* instruccion){
    uint8_t * registro = getRegistro(cpu, instruccion->val1);
    *registro = instruccion->val2;
    cpu->contexto->reg->pc++;

}
void op_sum(t_cpu* cpu, Intruction* instruccion){
    uint8_t * valor1 = getRegistro(cpu, instruccion->val1);
    uint8_t * valor2 = getRegistro(cpu, instruccion->val2);
    *valor1 = *valor1 + *valor2;
    cpu->contexto->reg->pc++;

}
void up_sub(t_cpu* cpu, Intruction* instruccion){
    uint8_t * valor1 = getRegistro(cpu, instruccion->val1);
    uint8_t * valor2 = getRegistro(cpu, instruccion->val2);
    *valor1 = *valor1 - *valor2;

    cpu->contexto->reg->pc++;

}
void op_jnz(t_cpu* cpu, Intruction* instruccion){
    uint8_t * valor1 = getRegistro(cpu, instruccion->val1);
    if(instruccion->val2  != 0 ){
        cpu->contexto->reg->pc = instruccion->val2;
    }

    cpu->contexto->reg->pc++;

}
void op_copy_memory(t_cpu* cpu, Intruction* instruccion){
    cpu->contexto->reg->pc;

}
void op_mov_in(t_cpu* cpu, Intruction* instruccion){
    cpu->contexto->reg->pc;

}
void op_mov_out(t_cpu* cpu, Intruction* instruccion){
    cpu->contexto->reg->pc;
}
void op_mutex_create(t_cpu* cpu, Intruction* instruccion){
    cpu->contexto->reg->pc;
}
void op_mutex_lock(t_cpu* cpu, Intruction* instruccion){
    cpu->contexto->reg->pc;
}


// ─────────────────────────────────────────────────────────────────────────────
// MUTEX_UNLOCK
// val1 = nombre del mutex (string literal)
// → Manda al Scheduler: opcode + nombre_mutex. No bloquea.
// ─────────────────────────────────────────────────────────────────────────────
void op_mutex_unlock(t_cpu* cpu, Intruction* instruccion) {
    log_info(cpu->logger, "[MUTEX_UNLOCK] PID=%s mutex=%s",
             cpu->pid_proceso, instruccion->val1);

    t_paquete* paquete = crear_paquete(MUTEX_UNLOCK);
    agregar_a_paquete(paquete, instruccion->val1, strlen(instruccion->val1) + 1);
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);
}

// ─────────────────────────────────────────────────────────────────────────────
// MEM_ALLOC
// val1 = Id del Segmento (nombre de registro → dirección lógica base)
// val2 = Tamaño         (nombre de registro → cantidad de bytes)
// → Manda al Scheduler: opcode + id_segmento + tamaño. No bloquea. --> Ver despues como vamos a manejar la seg memoria
// ─────────────────────────────────────────────────────────────────────────────
void op_mem_alloc(t_cpu* cpu, Intruction* instruccion) {
    Registros* reg = cpu->contexto->reg;

    uint32_t id_segmento = resolver_registro(reg, instruccion->val1);
    uint32_t tamanio     = resolver_registro(reg, instruccion->val2);

    log_info(cpu->logger, "[MEM_ALLOC] PID=%s id_seg=%u tamanio=%u",cpu->pid_proceso, id_segmento, tamanio);

    t_paquete* paquete = crear_paquete(MEM_ALLOC);
    agregar_a_paquete(paquete, &id_segmento, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio,     sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);
}

// ─────────────────────────────────────────────────────────────────────────────
// MEM_FREE
// val1 = Id del Segmento (nombre de registro → dirección lógica base)
// → Manda al Scheduler: opcode + id_segmento. No bloquea.  --> Ver despues como vamos a manejar la seg memoria
// ─────────────────────────────────────────────────────────────────────────────
void op_mem_free(t_cpu* cpu, Intruction* instruccion) {
    Registros* reg = cpu->contexto->reg;

    uint32_t id_segmento = resolver_registro(reg, instruccion->val1);

    log_info(cpu->logger, "[MEM_FREE] PID=%s id_seg=%u",cpu->pid_proceso, id_segmento);

    t_paquete* paquete = crear_paquete(MEM_FREE);
    agregar_a_paquete(paquete, &id_segmento, sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);
}

// ─────────────────────────────────────────────────────────────────────────────
// SLEEP
// val1 = Tiempo (nombre de registro → milisegundos)
// → Manda al Scheduler: opcode + tiempo. No bloquea.
// ─────────────────────────────────────────────────────────────────────────────
void op_sleep(t_cpu* cpu, Intruction* instruccion) {
    Registros* reg = cpu->contexto->reg;

    uint32_t tiempo = resolver_registro(reg, instruccion->val1);

    log_info(cpu->logger, "[SLEEP] PID=%s tiempo=%u ms",cpu->pid_proceso, tiempo);

    t_paquete* paquete = crear_paquete(SLEEP);
    agregar_a_paquete(paquete, &tiempo, sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);
}

// ─────────────────────────────────────────────────────────────────────────────
// STDOUT
// val1 = Registro Dirección Lógica
// val2 = Registro Tamaño
// → Manda al Scheduler: opcode + dir_logica + tamanio. No bloquea.
// ─────────────────────────────────────────────────────────────────────────────
void op_stdout(t_cpu* cpu, Intruction* instruccion) {
    Registros* reg = cpu->contexto->reg;

    uint32_t dir_logica = resolver_registro(reg, instruccion->val1);
    uint32_t tamanio    = resolver_registro(reg, instruccion->val2);

    log_info(cpu->logger, "[STDOUT] PID=%s dir=0x%X tamanio=%u",cpu->pid_proceso, dir_logica, tamanio);

    t_paquete* paquete = crear_paquete(STDOUT);
    agregar_a_paquete(paquete, &dir_logica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio,    sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);
}

// ─────────────────────────────────────────────────────────────────────────────
// STDIN
// val1 = Registro Dirección Lógica
// val2 = Registro Tamaño
// → Manda al Scheduler: opcode + dir_logica + tamanio. No bloquea. --> ver despues como vamos a manejar la memoria logica
// ─────────────────────────────────────────────────────────────────────────────
void op_stdin(t_cpu* cpu, Intruction* instruccion) {
    Registros* reg = cpu->contexto->reg;

    uint32_t dir_logica = resolver_registro(reg, instruccion->val1);
    uint32_t tamanio    = resolver_registro(reg, instruccion->val2);

    log_info(cpu->logger, "[STDIN] PID=%s dir=0x%X tamanio=%u",cpu->pid_proceso, dir_logica, tamanio);

    t_paquete* paquete = crear_paquete(STDIN);
    agregar_a_paquete(paquete, &dir_logica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio,    sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);
}

// ─────────────────────────────────────────────────────────────────────────────
// INIT_PROC
// val1 = Archivo de instrucciones (string literal, ej: "proceso.asm")
// val2 = Prioridad (string literal numérico, ej: "5")
// → Manda al Scheduler: opcode + archivo + prioridad. No bloquea.
// ─────────────────────────────────────────────────────────────────────────────
void op_init_proc(t_cpu* cpu, Intruction* instruccion) {
    // val2 es prioridad como string literal numérico, no un registro
    uint32_t prioridad = (uint32_t)atoi(instruccion->val2);

    log_info(cpu->logger, "[INIT_PROC] PID=%s archivo=%s prioridad=%u",cpu->pid_proceso, instruccion->val1, prioridad);

    t_paquete* paquete = crear_paquete(INIT_PROC);
    agregar_a_paquete(paquete, instruccion->val1, strlen(instruccion->val1) + 1);
    agregar_a_paquete(paquete, &prioridad,        sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);
}

// ─────────────────────────────────────────────────────────────────────────────
// EXIT
// Sin operandos.
// → Manda al Scheduler: opcode + pid. La CPU se detiene.
// ─────────────────────────────────────────────────────────────────────────────
void op_exit(t_cpu* cpu, Intruction* instruccion) {
    (void)instruccion;

    log_info(cpu->logger, "[EXIT] PID=%s finalizando", cpu->pid_proceso);

    t_paquete* paquete = crear_paquete(EXIT);
    // Mandamos el PID para que el Scheduler sepa qué proceso terminó
    agregar_a_paquete(paquete, cpu->pid_proceso, strlen(cpu->pid_proceso) + 1);
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);

    // EXIT sí detiene la CPU — no hay próxima instrucción
    cpu->ejecutando = 0;
}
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
void op_mutex_unlock(t_cpu* cpu, Intruction* instruccion){

}
void op_mem_alloc(t_cpu* cpu, Intruction* instruccion){

}
void op_mem_free(t_cpu* cpu, Intruction* instruccion){

}
void op_sleep(t_cpu* cpu, Intruction* instruccion){

}
void op_stdout(t_cpu* cpu, Intruction* instruccion){

}
void op_stdin(t_cpu* cpu, Intruction* instruccion){

}
void op_init_proc(t_cpu* cpu, Intruction* instruccion){

}
void op_exit(t_cpu* cpu, Intruction* instruccion){

}
# ADR 0003: FL Link nunca espera en el hilo de mensajes

Estado: Aceptada · 10 dic 2026

## Contexto

El script de FL corre en el hilo principal de FL, que es el mismo que el de la ventana del plugin. Si el plugin espera una respuesta de FL en ese hilo, ninguno de los dos avanza y FL se congela. El servidor MCP de la v1 ya espera hasta 20-25 s al hilo de mensajes (F7).

## Decisión

La capa FL Link tiene hilo propio y entrega resultados con `callAsync`. Las herramientas MCP `fl_*` esperan en el hilo del servidor. La interfaz nunca bloquea: muestra estados (`desconectado`, `sin_script`, `ocupado`, `listo`, `listo_sin_pyscript`). Antes de escribir se comprueba `general.safeToEdit()`.

## Consecuencias

Prueba automática A11: un FL falso que tarda 30 s o no responde no debe colgar ni la interfaz ni el MCP. Lecturas de parámetros de 10 en 10 y solo con el panel visible.

## Referencias

`docs/2.0/arquitectura.md` §2.5, §4.2 y §6

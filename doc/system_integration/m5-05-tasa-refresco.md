# M5-05 — Medición de tasa de refresco

**Generado por:** Codex (OpenAI)
**Guiado por:** Mariano Mora
**Propósito:** registrar la medición cuantitativa de NFR-3 para el issue #49.

## Resultado

Corrida automatizada el 2026-12-05, con los tres instrumentos activos durante
65 s. Se descartaron los primeros 3 s de arranque y se contabilizaron 62 bins
de un segundo. Frecuencia de muestreo: 48 kHz; productor sintético continuo de
1 kHz, canales A y B; bloque de 240 muestras (5 ms). Los resultados cumplen
los mínimos del criterio de aceptación:

| Instrumento | Mínimo requerido | Mínimo medido | Promedio | Máximo | Resultado |
|---|---:|---:|---:|---:|---|
| Osciloscopio | 20 FPS | 31 FPS | 31,29 FPS | 33 FPS | Cumple |
| Analizador de espectro | 10 FPS | 31 FPS | 31,29 FPS | 33 FPS | Cumple |
| Espectrograma | 20 FPS | 31 FPS | 31,29 FPS | 33 FPS | Cumple |

El productor reportó **0 bloques rechazados** durante la corrida. Los datos
crudos, un registro por segundo, están en
[`results/m5-05-refresh-48000.csv`](results/m5-05-refresh-48000.csv).

También se repitió la corrida completa con el ejecutable compilado con
AddressSanitizer y UndefinedBehaviorSanitizer: osciloscopio 31/31,24/32 FPS
(mínimo/promedio/máximo), analizador 31/31,24/32 FPS y espectrograma
30/31,23/32 FPS. Los tres cumplieron en los 62 bins, sin bloques rechazados
ni reportes de sanitizadores. El registro está en
[`results/m5-05-refresh-48000-asan.csv`](results/m5-05-refresh-48000-asan.csv).

## Método y alcance

`tools/m5_05_refresh_rate_probe.cpp` inicia el `instrument_worker` y las tres
implementaciones de instrumentos existentes. Un productor auxiliar entrega
bloques de señal sintética al `frame_queue`. Cada enlace se consulta con un
`QTimer` de 33 ms, igual que las vistas de la GUI, y se cuenta cada
`update_frame()` exitoso. Por tanto, se cuantifican cuadros completos
disponibles/recibidos por los enlaces en la ruta real del worker. El binning de
un segundo permite verificar el mínimo en cada intervalo y obtener mínimo,
promedio y máximo; no depende de una impresión visual del contador.

La prueba no abre micrófono ni servidor de audio y no mide el tiempo de
repintado del sistema de ventanas. Verifica el flujo de cuadros hasta los
enlaces y el mismo criterio de recepción usado por los contadores visibles.
La señal continua mantiene activo el disparo del osciloscopio; no aplican las
excepciones de instrumento detenido o esperando disparo.

Para repetirla desde la raíz del repositorio:

```sh
meson compile -C builddir m5_05_refresh_rate_probe
./builddir/m5_05_refresh_rate_probe 48000 65 /tmp/m5-05-refresh.csv
```

El código de salida es 0 si todos los bins medidos cumplen sus respectivos
umbrales; en otro caso es 1. La Fs se pasa como argumento y no está fijada en
la implementación.

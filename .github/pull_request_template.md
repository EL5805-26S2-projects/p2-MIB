# Pull Request

<!-- Antes de crear el PR, revisar que la rama base sea la correcta:
     rama de milestone o develop. Solo la entrega final va a main. -->

## Descripción

<!-- Explicar brevemente qué cambia este Pull Request y por qué es necesario. -->

## Issues relacionados

<!-- Listar los issues que resuelve este PR, p. ej. "#12, #13".
     Como el PR no va a main, GitHub no cierra los issues solo:
     cerrarlos a mano después del merge. -->

Issues: #

## Tipo de cambio

<!-- Marcar las opciones que correspondan: -->

* [ ] Nueva funcionalidad
* [ ] Corrección de error
* [ ] Refactorización
* [ ] Pruebas o benchmarks
* [ ] Documentación
* [ ] Build / configuración
* [ ] Integración de ramas (milestone → develop, o develop → main)

## Cambios realizados

<!-- Resumir los cambios principales realizados en este PR. -->

*
*

## Validación

<!-- Indicar brevemente cómo se verificó que los cambios funcionan correctamente. -->

* [ ] Compila sin advertencias.
* [ ] Los archivos respetan `.clang-format`.
* [ ] Las pruebas pasan con ASan y UBSan.
* [ ] Se probó en la aplicación con micrófono o archivos, si aplica.
* [ ] Se agregó o actualizó el benchmark en `bm_dsp`, si aplica.

**Detalle de validación:**

<!-- Ejemplo: pruebas unitarias nuevas, señales y Fs usadas, resultados medidos. -->

## Reglas del proyecto

* [ ] No usa una frecuencia de muestreo fija (CON-6).
* [ ] No modifica las interfaces de los instrumentos ni el código protegido (CON-2, CON-4).
* [ ] Los instrumentos no usan Qt ni crean hilos (CON-3).
* [ ] El código del hilo de audio no reserva memoria, no bloquea, no hace E/S ni crea planes FFTW (NFR-1).
* [ ] `main.cpp` solo crea y conecta objetos (CON-5).
* [ ] Los archivos generados con IA tienen su encabezado de atribución y su entrada en `IA_MANIFEST.txt`.

## Checklist

* [ ] El PR contiene únicamente cambios relacionados con su objetivo.
* [ ] No se agregaron archivos generados, temporales o de caché.
* [ ] La documentación fue actualizada si el cambio lo requiere.
* [ ] La rama está actualizada con su rama base.
* [ ] El PR está listo para revisión.

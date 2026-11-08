# Convención de commits

Este documento define el formato de los mensajes de commit del proyecto, con el fin de que el historial sea claro y permita entender cada cambio sin necesidad de abrir el código. Además, el profesor puede revisar los commits de cada integrante, por lo que es importante que los mensajes sean descriptivos.

## Formato

```
tipo: descripción corta

Descripción larga opcional.

Issue: #12
```

- **Título:** indica *qué se hizo*.
  - Máximo 72 caracteres.
  - En minúscula y sin punto final.
  - Con el verbo en infinitivo: "agregar", "corregir", "mover".
- **Descripción larga (opcional):** indica *cómo* o *por qué* se hizo el cambio, cuando no es evidente. Se separa del título con una línea en blanco.
- **`Issue: #n` (opcional):** relaciona el commit con su issue en GitHub.

## Tipos

| Tipo | Uso |
|---|---|
| `add:` | Agregar algo nuevo: clase, función, archivo o funcionalidad |
| `update:` | Modificar o mejorar algo existente, sin tratarse de un error |
| `fix:` | Corregir un error |
| `refactor:` | Reorganizar el código sin cambiar su comportamiento |
| `test:` | Agregar o modificar pruebas o benchmarks |
| `doc:` | Documentación, comentarios, informe e IA_MANIFEST |
| `build:` | meson, clang-format, .gitignore y configuración del repositorio |
| `style:` | Cambios únicamente de formato (clang-format), sin cambios de lógica |

## Ejemplos

Commit con descripción larga:

```
add: detector de disparo con histéresis

Ubica el cruce por el nivel con interpolación lineal entre muestras
para obtener precisión sub-muestra. La histéresis evita disparos
falsos con ruido (NFR-7).

Issue: #12
```

Commits de una sola línea:

```
build: agregar .clang-format y .gitignore
update: limitar bandas del ecualizador a 0,45 Fs
fix: hueco de una columna al cambiar el traslape
refactor: mover cálculo de ventanas a clase compartida
test: agregar pruebas de calibración del analizador
doc: documentar diseño del osciloscopio
```

## Buenas prácticas

- **Commits pequeños y frecuentes:** cada commit debe corresponder a un cambio con sentido propio, y el proyecto debe compilar después de cada uno.
- **Un tipo por commit:** si un cambio agrega una función y además reformatea otro archivo, se deben hacer dos commits.
- **Mensajes descriptivos:** no se deben usar mensajes como "wip", "cambios" o "arreglos varios".
- **Autoría propia:** cada integrante realiza los commits de su propio trabajo, de modo que el historial refleje el aporte real de cada persona.
- **Código generado con IA:** puede indicarse en la descripción del commit, pero esto no reemplaza el encabezado de atribución en el archivo ni la entrada en `IA_MANIFEST.txt`.

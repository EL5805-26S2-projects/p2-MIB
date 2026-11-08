# Pull requests y revisión de código

Este documento explica cómo se abrirán, revisarán e integrarán los pull requests (PR) del proyecto. Todo cambio llega a `develop`, y en la entrega final a `main`, por medio de un pull request.

## Destino y revisión de cada PR

| Desde | Hacia | Revisión |
|---|---|---|
| Rama hija | Su rama de trabajo | Opcional (recomendada) |
| Rama de trabajo | `develop` | **Obligatoria** |
| `develop` | `main` (entrega final) | **Obligatoria**, preferiblemente de los otros dos integrantes |

> **Importante:** al crear un PR, GitHub propone `main` como rama base por defecto. Se debe cambiar a `develop` o a la rama de la cual se partió.

## Apertura de un PR

1. Actualizar la rama con su rama base antes de abrir el PR (ver la [estrategia de ramas](branch-strategy.md)).
2. Crear el PR en GitHub y seleccionar la rama base correcta.
3. **Título:** debe coincidir con el título del issue, por ejemplo `Osciloscopio: detector de disparo con histéresis`. Si el PR integra un milestone completo, se usa el nombre del milestone, por ejemplo `M1 · Osciloscopio`.
4. **Descripción:** se completa automáticamente con la plantilla del repositorio. Se debe llenar cada sección y marcar las casillas que correspondan.
5. Asignar a otro integrante como **reviewer**.

Si el trabajo aún no está terminado pero se desea mostrar el avance, el PR puede abrirse como **Draft**.

## Plantilla

La plantilla se encuentra en `.github/pull_request_template.md` y contiene las siguientes secciones:

- **Descripción:** qué cambia y por qué es necesario.
- **Issues relacionados:** números de los issues que resuelve el PR (`Issues: #12, #13`).
- **Tipo de cambio:** funcionalidad, corrección, refactorización, pruebas, documentación, build o integración de ramas.
- **Cambios realizados:** resumen de los cambios principales.
- **Validación:** compilación sin advertencias, formato, pruebas con ASan y UBSan, prueba en la aplicación y benchmark, según corresponda.
- **Reglas del proyecto:** restricciones del enunciado que deben cumplirse siempre.
  - sin Fs fija;
  - sin modificar las interfaces ni el código protegido;
  - instrumentos sin Qt ni hilos propios;
  - reglas de tiempo real en el hilo de audio;
  - `main.cpp` limitado a crear y conectar objetos;
  - atribución de IA.
- **Checklist:** el PR contiene solo cambios de su objetivo, no incluye archivos temporales, la documentación está actualizada y la rama está al día con su rama base.

## Revisión de un PR

La persona encargada de la revisión debe:

1. Leer el código y comprender su funcionamiento, ya que en la defensa cualquier integrante puede recibir preguntas sobre cualquier parte del proyecto.
2. Verificar que las casillas marcadas en la plantilla sean correctas y, de ser posible, compilar y ejecutar las pruebas.
3. Dejar comentarios sobre lo que no esté claro o pueda mejorarse.
4. Aprobar el PR cuando esté listo (*Approve*) o solicitar cambios (*Request changes*).

Las revisiones se reparten mediante una rotación fija: **A revisa a B, B revisa a C y C revisa a A.** De esta forma, la carga de revisión se distribuye y cada integrante conoce el código de otra área.

## Merge

- **Responsable:** el autor no realiza el merge de su propio PR hacia `develop` o `main`; lo realiza la persona que lo revisó y aprobó. Como no es posible configurar reglas de protección en el repositorio, esta convención garantiza que todo cambio pase por revisión.
- **Tipo de merge:** se utiliza siempre **Create a merge commit**. No se deben usar *Squash and merge* ni *Rebase and merge*, para conservar en el historial la autoría de cada commit.
- **Después del merge:**
  1. Eliminar la rama (GitHub muestra la opción).
  2. **Cerrar manualmente los issues resueltos**, ya que GitHub solo los cierra automáticamente cuando el PR llega a `main`.

# Estrategia de ramas

Este documento explica cómo se organizarán las ramas del repositorio para trabajar en paralelo sin afectar el trabajo de los demás integrantes del grupo.

## Ramas principales

| Rama | Propósito |
|---|---|
| `main` | Versión final del proyecto. Solo recibe cambios en la **entrega final**, desde `develop`. |
| `develop` | Rama de integración, donde se reúne todo el trabajo terminado y revisado. Nace de `main`. |

No se trabaja directamente en `main` ni en `develop`; todo cambio ingresa por medio de un pull request.

## Ramas de trabajo

El trabajo se realiza en ramas que salen de `develop`. Una rama de trabajo puede abarcar:

- **Un milestone completo**, por ejemplo todo el osciloscopio.
- **Un solo issue**, por ejemplo el detector de disparo.

Una rama de trabajo también puede tener sus propias ramas hijas. Esto resulta útil cuando un milestone se desarrolla en una rama y cada uno de sus issues en una rama hija de ella:

```
main
└── develop
    ├── feature/osciloscopio               ← rama del milestone
    │   ├── feature/disparo-osciloscopio   ← rama hija para un issue
    │   └── feature/traza-osciloscopio     ← rama hija para otro issue
    └── feature/fase-analizador            ← rama de un solo issue
```

Cada rama hija se integra a la rama de la que salió. Una vez completado el trabajo, la rama se integra a `develop` mediante su pull request.

## Nombres de las ramas

El nombre de cada rama sigue el formato `tipo/nombre-significativo`, en minúscula y con guiones en lugar de espacios.

| Prefijo | Uso |
|---|---|
| `feature/` | Funcionalidad nueva |
| `fix/` | Corrección de errores |
| `refactor/` | Reorganización del código sin cambiar su comportamiento |
| `test/` | Pruebas y benchmarks |
| `doc/` | Documentación, informe e IA_MANIFEST |
| `build/` | Configuración del repositorio, meson y clang-format |

Ejemplos: `feature/fft-osciloscopio`, `fix/huecos-espectrograma`, `doc/informe`.

> **Importante:** Git no permite que una rama tenga el mismo nombre que la "carpeta" de otra. Si existe `feature/osciloscopio`, no es posible crear `feature/osciloscopio/disparo`. Para las ramas hijas se deben usar nombres al mismo nivel, como `feature/disparo-osciloscopio`. Por la misma razón, no debe existir una rama llamada únicamente `feature` o `doc`.

## Flujo de trabajo

1. Actualizar la rama de la cual se va a partir:
   ```bash
   git switch develop
   git pull
   ```
2. Crear la rama de trabajo:
   ```bash
   git switch -c feature/disparo-osciloscopio
   ```
3. Realizar commits pequeños según la [convención de commits](commit-convention.md).
4. Subir la rama al repositorio:
   ```bash
   git push -u origin feature/disparo-osciloscopio
   ```
5. Abrir un pull request hacia la rama de la cual se partió, según la [guía de pull requests](pull-requests.md).
6. Eliminar la rama después del merge.

## Actualización de las ramas

Si una rama se mantiene activa durante varios días, se recomienda incorporar con frecuencia los cambios de su rama base, para evitar conflictos grandes al momento de integrarla:

```bash
git fetch origin
git merge origin/develop
```

Si la rama sale de otra rama de trabajo, se sustituye `develop` por el nombre de esa rama. Los conflictos se resuelven siempre en la rama de trabajo, nunca en `develop` ni en `main`.

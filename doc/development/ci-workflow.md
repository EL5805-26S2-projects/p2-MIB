# Integración continua (CI)

Este documento explica las verificaciones automáticas que se ejecutan en GitHub Actions cada vez que se abre o actualiza un pull request. Su objetivo es detectar errores antes de que lleguen a `develop` o `main`, en especial los que la rúbrica del proyecto penaliza.

## Verificaciones

Los workflows se encuentran en `.github/workflows/`.

| Verificación | Archivo | Se ejecuta en | Qué revisa |
|---|---|---|---|
| **Formato** | `format.yml` | Todo PR | Que los archivos C++ modificados respeten `.clang-format` |
| **Archivos protegidos** | `build-test.yml` | PR hacia `develop` y `main` | Que no se hayan modificado ni eliminado archivos de `include/core`, `src/core`, `include/backends`, `src/backends`, `tests` e `include/instruments` (CON-2, CON-4). Sí se permite agregar archivos nuevos en esas carpetas. |
| **Compilación y pruebas** | `build-test.yml` | PR hacia `develop` y `main` | Que el proyecto compile sin advertencias (`-Werror`), que las pruebas pasen con ASan y UBSan y que `bm_dsp` se ejecute sin errores (NFR-22, NFR-23) |

El resultado aparece al final de cada PR: ✓ en verde si todo está correcto o ✗ en rojo si algo falló. Para ver el detalle de un error se usa el enlace *Details* o la pestaña *Actions* del repositorio.

## Reglas

- **No se realiza el merge de un PR con alguna verificación en rojo.** Primero se corrige el problema en la rama y se vuelve a subir; la CI se ejecuta de nuevo automáticamente.
- GitHub no bloquea el merge aunque la CI falle, ya que no es posible configurar reglas de protección en el repositorio. Por eso, cumplir esta regla depende del equipo.

## Recomendaciones para evitar fallos

**Formato.** La CI usa **clang-format 21.1**. Si cada integrante tiene otra versión, un archivo puede verse bien en local y fallar en GitHub. Para usar la misma versión:

```bash
sudo apt install pipx
pipx install "clang-format==21.1.*"
clang-format --version
```

Antes de hacer commit, se aplica el formato a los archivos modificados:

```bash
clang-format -i archivo.cpp archivo.h
```

**Compilación y pruebas.** Se puede reproducir en local la misma compilación que hace la CI:

```bash
meson setup build-ci -Dbuildtype=debugoptimized -Dwerror=true -Db_sanitize=address,undefined
meson compile -C build-ci
meson test -C build-ci --print-errorlogs
```

Se compila en `debugoptimized` (`-O2 -g`) y no en `debug` (`-O0`): ASan y UBSan revisan lo mismo, pero la suite completa baja de unos 9 min a unos 2 min, por las pruebas de aceptación de los instrumentos. El tiempo límite de la suite en `meson.build` es de 1200 s, para que también termine compilada en `debug`. `scripts/check.sh` usa estas mismas opciones.

La CI usa GCC 13 (Ubuntu 24.04). Si aparece una advertencia que no aparece en local, probablemente se deba a la diferencia de versión del compilador, pero igual debe corregirse.

**Archivos protegidos.** Si esta verificación falla, se debe revertir el cambio en el archivo indicado. Un caso común es aplicar `clang-format` a carpetas completas: se debe aplicar solo a los archivos propios.

## Notas

- La ejecución completa tarda unos minutos (la mayor parte son las pruebas de aceptación). Si se suben varios commits seguidos, la CI cancela las ejecuciones anteriores y solo corre la última.
- Si se agrega una dependencia nueva en `meson.build`, también debe agregarse su paquete en el paso *Instalar dependencias* de `build-test.yml`; de lo contrario, la CI fallará en el paso *Configurar*.

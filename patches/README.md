# Patches por versão do Mesa

Cada diretório corresponde a uma versão do Mesa (`mesa-<versão>.tar.xz`) e
contém:

- `000N-*.patch` — patches no formato `-p1` (aplicam com `patch -p1` ou
  `git apply`);
- `mesa3d.hash` — sha256/sha512 do tarball oficial e o hash de
  `docs/license.rst` (usado pelo Buildroot);
- `README.md` — descrição dos patches daquela versão e o que foi medido.

O `scripts/apply.sh` escolhe o diretório pela versão lida do `meson.build` do
Mesa.

| Versão do Mesa | Diretório | Situação |
| --- | --- | --- |
| 26.3.3 | [`mesa-26.3.3/`](mesa-26.3.3/) | **validada** no X55 (RK3566, Mali-G52 r1, Bifrost v7) e no Buildroot 2025.02 do GIOCHI-SYSTEM |

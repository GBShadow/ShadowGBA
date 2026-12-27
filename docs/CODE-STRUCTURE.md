# 🗺️ Estrutura de Código e Arquitetura — ShadowGBA

> Mapa de referência para humanos e agentes de IA sobre a organização real do repositório **ShadowGBA** (fork de `TempGBA4PSP-mod` para PSP).

---

## 🏗️ Visão Geral da Arquitetura

- **Plataforma:** PlayStation Portable (PSP) — `PSP_FW_VERSION = 371`, `PSP_LARGE_MEMORY = 1`
- **Linguagem:** C e Assembly MIPS Allegrex (`-march=allegrex -mabi=eabi`)
- **Build System:** GNU Make + PSPSDK (`source/Makefile` → `EBOOT.PBP`)
- **Ponto de Entrada:** `source/src/main.c`

---

## 📂 Mapa de Diretórios e Responsabilidades

```text
ShadowGBA/
├── README.md                  # Apresentação do fork, artes, build e créditos
├── AGENTS.md                  # Governança para agentes de IA e bloco agent-memory
├── source/
│   ├── Makefile               # Makefile principal (gera Target TempGBA / EBOOT.PBP)
│   ├── res/
│   │   └── ICON0.png          # Ícone legado do upstream usado atualmente pelo Makefile
│   ├── src/
│   │   ├── main.c / main.h    # Inicialização, loop principal e orquestração
│   │   ├── cpu.*              # Núcleo de emulação ARM7TDMI / MIPS
│   │   ├── memory.*           # Mapeamento de memória GBA e savestates
│   │   ├── video.*            # Renderização via PSP GU (escala, filtro, frameskip)
│   │   ├── sound.*            # Saída de áudio via pspsound / pspaudio
│   │   ├── input.*            # Mapeamento de botões e analógico do PSP
│   │   ├── gui.*              # Interface do menu, browser de ROMs e configurações
│   │   ├── cheats.c           # Sistema de cheats (importado do gpSP kai)
│   │   ├── mh_print.*         # Renderização de fonte/texto
│   │   ├── ch_print.*         # Suporte a caracteres chineses
│   │   ├── zip.* / png.*      # Leitura de arquivos compactados e PNG
│   │   ├── ku_bridge.*        # Ponte kernel/user mode do PSP
│   │   ├── exception.*        # Tratamento de exceções
│   │   ├── mips_stub.*        # Stubs em Assembly MIPS
│   │   ├── libpower/          # libpsppower.a (clock/energia PSP)
│   │   └── zlib/              # Código embutido da biblioteca zlib
│   ├── prx/
│   │   ├── ku_bridge/         # PRX de ponte kernel/user
│   │   └── exceptionHandler/  # PRX de captura de exceções + teste
│   └── SDK/                   # Headers e libs auxiliares do PSP
├── documents/                 # Documentação original do upstream (cheats, diretório, créditos)
├── docs/
│   ├── assets/                # Kit visual pixel art do ShadowGBA (ICON0, PIC0, PIC1, SPLASH, NO_COVER)
│   ├── DESIGN.md              # Design system Pixel GBA, paleta, controles e links do Doop
│   ├── CODE-STRUCTURE.md      # Este documento
│   └── INDEX.md               # Catálogo de decisões, regras, erros e débitos
└── scripts/
    └── sync_docs.py           # Validação e sincronização automática de docs/INDEX.md
```

---

## 🔒 Fronteiras e Invariantes

1. **Core vs Interface:** Mudanças visuais (novo tema *Pixel GBA*, paleta dark, placeholders de capa e dicas de botões `○`/`×`/`△`/`□`) devem permanecer confinadas em `gui.*`, renderização de texto/UI e recursos em `res/` — sem introduzir regressões em `cpu.*`, `memory.*`, `sound.*` ou `video.*`.
2. **Warnings como erro:** `source/Makefile` compila com `-Wall -Wundef -Wpointer-arith -Wbad-function-cast -Wwrite-strings -Wmissing-prototypes -Wsign-compare -Werror`. Mantenha o código limpo e com protótipos corretos.
3. **Alinhamento de assets PSP:** Antes de integrar as artes de `docs/assets/` ao `EBOOT.PBP`, valide dimensões e formatos exatos exigidos pelo XMB do PSP (detalhados em [`docs/DESIGN.md`](./DESIGN.md)).

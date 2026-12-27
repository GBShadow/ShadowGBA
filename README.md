<p align="center">
  <img src="docs/assets/SPLASH.PNG" alt="ShadowGBA — PSP Homebrew Edition" width="480" />
</p>

<h1 align="center">ShadowGBA</h1>

<p align="center">
  Emulador de Game Boy Advance para PlayStation Portable (PSP), fork de <a href="https://github.com/phoe-nix/TempGBA4PSP-mod">TempGBA4PSP-mod</a> com identidade visual própria <strong>Pixel GBA</strong> (azul-escuro, creme e âmbar).
</p>

<p align="center">
  <img src="docs/assets/ICON0.PNG" alt="ShadowGBA ICON0" width="144" height="80" />
</p>

---

## Sobre o Projeto

**ShadowGBA** é um fork privado em desenvolvimento baseado no **TempGBA4PSP-mod** (`TempGBA4PSP-26731020` com melhorias do `gpSP kai` e `TempGBA-mod-dstwo-26750220`). O objetivo é manter a base consolidada de emulação para PSP e evoluir a experiência visual e a usabilidade com foco em legibilidade na tela nativa de `480×272`.

### Status Atual
- Fork criado com histórico completo do upstream (`upstream` → `phoe-nix/TempGBA4PSP-mod`).
- Identidade visual **ShadowGBA**, kit de artes PSP (`EBOOT.PBP`) e protótipos das 5 telas **Pixel GBA** prontos.
- Governança do repositório e `agent-memory` inicializados (`AGENTS.md`, `docs/`, `scripts/sync_docs.py`).
- **Próxima etapa:** integrar as artes ao `source/Makefile` / `source/res/` e implementar a nova UI em `source/src/gui.*`.

---

## Artes do Projeto (`docs/assets/`)

Todas as imagens foram criadas em pixel art seguindo a paleta **Pixel GBA** (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#f5a623`) e exportadas nas dimensões exatas do PSP:

| Preview | Arquivo | Dimensão | Descrição |
| :---: | --- | --- | --- |
| <img src="docs/assets/ICON0.PNG" alt="ICON0.PNG" width="144" /> | `docs/assets/ICON0.PNG` | `144 × 80` | Ícone exibido no XMB do PSP |
| <img src="docs/assets/PIC0.PNG" alt="PIC0.PNG" width="155" /> | `docs/assets/PIC0.PNG` | `310 × 180` (RGBA) | Logo flutuante sobre o fundo do XMB |
| <img src="docs/assets/PIC1.PNG" alt="PIC1.PNG" width="240" /> | `docs/assets/PIC1.PNG` | `480 × 272` | Fundo em tela cheia do XMB (lado esquerdo limpo) |
| <img src="docs/assets/SPLASH.PNG" alt="SPLASH.PNG" width="240" /> | `docs/assets/SPLASH.PNG` | `480 × 272` | Tela de splash / abertura |
| <img src="docs/assets/NO_COVER.PNG" alt="NO_COVER.PNG" width="124" /> | `docs/assets/NO_COVER.PNG` | `124 × 84` | Placeholder padrão para jogos sem capa |

> Também há uma versão alternativa com fundo sólido em `docs/assets/PIC0_SOLID.PNG`.

---

## Convenção de Controles (Protótipo Pixel GBA)

| Botão PSP | Ação |
| :---: | --- |
| **Círculo (`○`)** | Confirmar / Selecionar / Launch / Edit |
| **X (`×`)** | Voltar / Cancelar / Close |
| **Triângulo (`△`)** | Pasta (`Folder`) |
| **Quadrado (`□`)** | Opções (`Options`) |
| **D-Pad (`▲▼`)** | Navegar |

---

## Estrutura do Repositório

```text
ShadowGBA/
├── source/          # Código-fonte C/ASM, zlib, PRXs, SDK e Makefile (PSPSDK)
├── documents/       # Documentação original do upstream (cheats, diretórios, créditos)
├── docs/
│   ├── assets/      # Artes pixel art do ShadowGBA para PSP
│   ├── DESIGN.md    # Paleta, tokens, controles e referências dos protótipos Doop
│   ├── CODE-STRUCTURE.md
│   └── INDEX.md     # Índice de governança do projeto
├── scripts/
│   └── sync_docs.py # Sincronização e checagem de docs/INDEX.md
└── AGENTS.md        # Diretrizes para agentes de IA e agent-memory
```

---

## Como Compilar e Testar (PSP + PPSSPP)

### Opção 1 — Docker (`pspdev`) + PPSSPP (Recomendado no Windows)

1. Certifique-se de que o **Docker Desktop** está em execução.
2. Compile o `EBOOT.PBP`:
   ```powershell
   .\scripts\build-psp.ps1
   ```
   *(Para limpar artefatos: `.\scripts\build-psp.ps1 -Clean`)*
3. Abra o `EBOOT.PBP` no **PPSSPP** (instalado via `winget install --id PPSSPPTeam.PPSSPP --exact`):
   ```powershell
   .\scripts\run-ppsspp.ps1
   ```

### Opção 2 — PSPSDK Local

Se tiver o **PSPSDK** instalado e `psp-config` disponível no `PATH`:

```bash
cd source
make
```

O build gera o executável `EBOOT.PBP` (alvo `TempGBA`). Veja detalhes em [`source/Makefile`](source/Makefile) e [`docs/CODE-STRUCTURE.md`](docs/CODE-STRUCTURE.md).

> **Nota de validação:** O **PPSSPP** é ótimo para testar UI (`480×272`), navegação, `ICON0`/`PIC0`/`PIC1` e menus; para validação final de performance, memória e `ku_bridge` em kernel mode, teste também em hardware real de PSP.

---

## Documentação e Governança

- [`AGENTS.md`](AGENTS.md) — Guia do repositório e integração com `agent-memory`
- [`docs/DESIGN.md`](docs/DESIGN.md) — Design system **Pixel GBA**, artes e protótipos no Doop
- [`docs/CODE-STRUCTURE.md`](docs/CODE-STRUCTURE.md) — Arquitetura real do código-fonte
- [`docs/INDEX.md`](docs/INDEX.md) — Catálogo de decisões, regras, erros e débitos técnicos
- [`documents/readme.txt`](documents/readme.txt) — Documentação original do upstream

---

## Créditos, Referências e Origem

Este projeto é derivado diretamente de **[phoe-nix/TempGBA4PSP-mod](https://github.com/phoe-nix/TempGBA4PSP-mod)** (mantido aqui como remote `upstream`).

### Repositório e Releases Originais
- **Upstream GitHub:** [https://github.com/phoe-nix/TempGBA4PSP-mod](https://github.com/phoe-nix/TempGBA4PSP-mod)
- **Base original citada no upstream (`TempGBA4PSP-26731020`):** `http://www1.axfc.net/uploader/so/3063963`
- **Código importado pelo upstream:** `TempGBA-mod-dstwo-26750220`

### Alterações presentes no `TempGBA4PSP-mod`
- Funções de cheats portadas do **gpSP kai**
- Suporte a idioma chinês
- Função *restore*
- Ícone de menu atualizado

### Projetos e Referências Históricas (`documents/thanks.txt` e `source/Makefile`)
- **gpSP** — Gilead Kutnick (Exophase)
- **gpSP kai 3.1** — takka
- **TempGBA** — Nebuleon
- **Biblioteca de exibição de texto full-width** — mediumgauge
- **Geração de PNG e barra de volume** — código de `njemu` (NJ)
- **Especificações de hardware GBA:** *GBATEK* (Martin Korth) e *CowBite Virtual Hardware Specifications* (Tom Happ)
- **Referências de emuladores GBA para PC:** *VisualBoyAdvance* (Forgotten & VBA team) e *VisualBoyAdvance-M* (VBA-M team)

> Os arquivos originais de documentação continuam preservados em [`documents/readme.txt`](documents/readme.txt) e [`documents/thanks.txt`](documents/thanks.txt).

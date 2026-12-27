---
id: "DEB-TEC-001"
title: "Débito Técnico: Validação em hardware real PSP e 2x PPSSPP do Link Cable Ad-Hoc"
date: "2026-12-27"
severity: "media"
status: "aberto"
category: "debitos-tecnicos"
tags: ["debito-tecnico", "adhoc", "psp", "ppsspp", "teste"]
immutable: true
---

# ⚠️ DEB-TEC-001: Validação em hardware real PSP e 2x PPSSPP do Link Cable Ad-Hoc

> 🔒 **Corpo Imutável:** A descrição do problema identificado abaixo é congelada. Ao resolver este débito, adicione **apenas** a seção `## ✅ Resolução` no final deste arquivo e mude o status para `resolvido`.

## 📌 Descrição do Problema
A implementação de **Link Cable via PSP Ad-Hoc** (`source/src/adhoc_log.{h,c}`, `adhoc_link.{h,c}`, `adhoc_psp.c`, hooks SIO em `memory.c`, submenu e overlay em `gui.c`) foi validada apenas com testes unitários C em host (`test_adhoc_log.c`, `test_adhoc_link.c`) e compilação/link cruzado no Docker (`pspdev/pspdev:latest` → `source/EBOOT.PBP`).

Ainda **não** foi executado o teste em tempo de execução:
1. Em **2 instâncias do PPSSPP 2.0.2** com servidor PRO Ad-Hoc embutido (`127.0.0.1`).
2. Em **hardware real PSP ↔ PSP** (principalmente para validar `sceUtilityLoadNetModule`, `sceNetInit` e a reserva atual `PSP_HEAP_SIZE_KB(-800)` em `source/src/main.c:32`).
3. Em jogos reais (*Pokémon*, *Mario Kart*) para validar timing `IRQ_SERIAL` e compatibilidade de troca/batalha.

## 💥 Impacto e Risco
- **Risco:** Falha de inicialização de rede por falta de heap (`0x8002013A` / `PSP_HEAP_SIZE_KB(-800)`), diferença de comportamento entre PPSSPP e FW 3.71+ no hardware real, ou dessincronização de timing `SIO` em jogos específicos.
- **Severidade:** media

## 💡 Sugestão de Correção
Seguir integralmente o guia em `.specs/features/adhoc-link/ppsspp-test.md`:
1. Rodar 2 instâncias do PPSSPP com `Log level: Verbose` e `Debug overlay: On`, confirmar `CONN`, `PING`/`PONG` RTT e contadores `TX`/`RX` nos dois `adhoc_debug.log`.
2. Copiar `source/EBOOT.PBP` para dois PSPs reais, executar `Host Room` / `Join Room` e coletar `ms0:/PSP/GAME/ShadowGBA/adhoc_debug.log`.
3. Caso `sceNetInit` ou `sceUtilityLoadNetModule` retornem erro de memória no PSP físico, aumentar a reserva em `source/src/main.c:32` (ex.: `PSP_HEAP_SIZE_KB(-1536)` ou `-2048`).
4. Registrar evidências em `.specs/features/adhoc-link/validation.md` e mover este débito para `resolvido`.

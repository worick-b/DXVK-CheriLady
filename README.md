# WorickB DXVK-Cheri_Lady
~Cheri Cheri Lady

Uma edição customizada e ultraleve do **DXVK-Sarek** (Vulkan 1.1/1.2) com pós-processamento gráfico nativo, interface própria **ShawarmaUI_VK**, limitador de FPS de alta precisão, monitor de desempenho OSD e conversão automática para **Borderless Fullscreen**.

Projetado para extrair o máximo de desempenho e qualidade visual em placas de vídeo clássicas (como **AMD Radeon RX 560D / Polaris**) e processadores quad-core, sem depender de injetores externos como ReShade ou RivaTuner.

---

## Principais Recursos

* **Shader Pós-Processamento Nativo (SPIR-V):**
  * **Defog & Restauração de Cores:** Remove o véu acinzentado preservando brancos puros.
  * **Proteção de Pele Multiétnica (YCbCr):** Preserva tons naturais da pele sem estourar a saturação.
  * **Curva de Contraste em Luminância:** Realce de profundidade sem perda de detalhes nas sombras.
  * **FXAA com Proteção de Texto + Nitidez Adaptativa (CAS):** Suaviza serrilhados 3D sem borrar fontes do HUD.
  * **Cel-Shading & Deband:** Contornos suaves e eliminação de faixas de gradiente.
* **ShawarmaUI_VK:** Interface gráfica 100% escrita em C++17 e Vulkan instanciado (SDF + Atlas de Fonte nativo), com consumo mínimo de VRAM (~15 MB) e suporte a temas e idiomas (PT-BR / EN).
* **Limitador de FPS Integrado:** Controle preciso via QPC + Waitable Timer com perfil separado para janela em segundo plano.
* **Monitor OSD Assíncrono:** Leitura de FPS, Frametime, CPU, GPU, RAM e VRAM em thread dedicada (zero impacto na renderização).
* **Borderless Fullscreen Automático:** Impede trocas exclusivas de modo de vídeo no WSI Win32, eliminando travamentos ("Não Respondendo") e permitindo Alt+Tab instantâneo em jogos antigos.

---

## Atalhos Padrão

| Tecla | Ação |
| :--- | :--- |
| **`HOME`** ou **`INSERT`** | Abre / Fecha o menu da **ShawarmaUI_VK** |
| **`DELETE`** | Ativa / Desativa o **Limitador de FPS** |
| **`F9`** | Mostra / Oculta o **Monitor OSD** na tela |

---

## Como Instalar no Jogo

1. Baixe o pacote **`WorickB-DXVK-Suite`** na aba **Actions** (ou **Releases**) deste repositório.
2. Verifique se o executável do jogo é **64-bit (`x64`)** ou **32-bit (`x86`)**.
3. Copie as DLLs correspondentes para a **mesma pasta do `.exe` do jogo**:
   * **Jogos DirectX 9:** `d3d9.dll`
   * **Jogos DirectX 10 / 11:** `d3d11.dll`, `dxgi.dll` (e `d3d10core.dll` se necessário)
4. Inicie o jogo normalmente. As configurações são salvas automaticamente no arquivo `WorickBSuite.ini` na pasta do jogo.

---

## Créditos e Licença

Este projeto é uma versão modificada baseada no **[DXVK-Sarek](https://github.com/pythonlover02/DXVK-Sarek)** (por *pythonlover02*) e no **[DXVK](https://github.com/doitsujin/dxvk)** (por *Philip Rebohle*), distribuído sob os termos da **licença zlib** (veja o arquivo [`LICENSE`](LICENSE)).

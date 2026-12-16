# VoxStack – Backing Vocal Processor (VST3 / AU)

![VoxStack GUI](screenshot.png)

Kompletní „channel strip“ pro backvokály v jednom pluginu: čištění, dynamika, barva, uhnutí leadu, zdvojování/stackování a stereo.

## Signálová cesta

`Input → Low/High Cut → Breath Gate → De-Esser → Leveler → Glue Comp → Tone EQ → Lead Duck (SC) → Saturation (2× OS) → Stacker → Width/Mono Low → Mix → Output`

| Sekce | Co dělá | Ovládání |
|---|---|---|
| **Input / Filter** | Vstupní gain, low cut 12/24 dB/okt (backy potřebují víc spodku pryč než lead), volitelný high cut | Input, Low Cut, Slope, High Cut, HPF/LPF |
| **Breath Gate** | Expander/gate s hysterezí a hold – stáhne nádechy, šum a přeslechy mezi frázemi. Range nastavuje, jak moc (ne natvrdo do ticha) | Threshold, Range, Hold, Attack, Release |
| **De-Esser** | Split (stahuje jen sykavky) nebo Wide. Ve stacku se sykavky sčítají, proto je tu přímo. LISTEN = poslech detekovaného pásma | Freq, Threshold, Range, Mode, Listen |
| **Leveler** | Opto-styl, jeden knob, programově závislý release (dlouhé fráze drží stabilně) | Amount, Gain |
| **Glue Comp** | VCA kompresor s kolenem – backy „slepí“ dohromady | Threshold, Ratio, Knee, Attack, Release, Makeup |
| **Tone EQ** | Low shelf, **Pocket** (zvon 600 Hz–6 kHz pro uvolnění místa leadu), Air shelf | Low Freq/Gain, Pocket Hz/Gain/Q, Air Freq/Gain |
| **Lead Duck (SC)** | Sidechain z lead vokálu: širokopásmové stažení **+ dynamický zářez v prezenci**, jen když lead zpívá | Threshold, Depth, Pocket, Pocket Hz, Attack, Release |
| **Saturation** | Tape (liché) / Tube (sudé harmonické), 2× oversampling, Mix | Drive, Mix, Mode |
| **Stacker / Doubler** | 1–4 syntetické dablové hlasy: detune (pitch shift), rozdílné zpoždění, panorama, **Humanize** (náhodný drift ladění a timingu), Tone filtr hlasů. CENTER vypnuto = jen dably bez středu | Voices, Detune, Delay, Spread, Humanize, Level, Tone, Center |
| **Output** | M/S šířka 0–200 %, **Mono Low** (basy pod frekvencí do mona), Mix (latence kompenzovaná), Output | Width, Mono Low, Mix, Output |

Metry: In/Out peak s peak-hold, gain reduction všech 5 dynamických sekcí, korelace (fázová kontrola v monu), stav sidechainu.

Presety: Default, Tight Doubles, Wide Stack, Gang Vocals, Oohs & Aahs Pad, Behind the Lead (SC), Airy Harmonies, Lo-Fi Backs, Clean Single BV.

Další: mono vstup → stereo výstup (ideální na mono backvokální stopy), dvojklik na knob = výchozí hodnota, okno lze zvětšovat (60–180 %), stav se ukládá se songem.

## Build přes GitHub (stejně jako minule)

1. Na GitHubu vytvoř nový repozitář, např. `OndraCozy/VoxStack`.
2. Nahraj do něj **obsah** této složky (včetně skryté složky `.github`).
3. Záložka **Actions** → workflow *Build VoxStack* se spustí sám (běží na `macos-15`).
4. Po doběhnutí stáhni artefakt **VoxStack-macOS** (obsahuje VST3 i AU, universal Apple Silicon + Intel).

## Instalace na Mac

```bash
cp -R VoxStack.vst3 ~/Library/Audio/Plug-Ins/VST3/
cp -R VoxStack.component ~/Library/Audio/Plug-Ins/Components/
xattr -cr ~/Library/Audio/Plug-Ins/VST3/VoxStack.vst3 ~/Library/Audio/Plug-Ins/Components/VoxStack.component
```

Pak ve Studio One 6: *Options → Locations → VST Plug-ins → Reset Blacklist* a znovu skenovat.

## Sidechain v Studio One 6 (Lead Duck)

1. Vlož VoxStack na backvokální stopu (nebo na Bus s backy).
2. V hlavičce pluginu klikni na ikonu **Sidechain** a zaškrtni stopu s lead vokálem
   (nebo na lead stopě přidej **Send** do sidechainu VoxStacku).
3. Zapni sekci **LEAD DUCK** – v metrech uvidíš „SC: … dB“. Threshold nastav tak, aby duck reagoval jen na zpívaný lead.

## Tipy

- Na bus se 4+ backy: Glue Ratio 3–4, Pocket −3 až −5 dB okolo 2–3 kHz, Air +2 až +4.
- Pokud už máš nahrané skutečné dably, nech Stacker vypnutý nebo jen 1 hlas s malým Detune pro šířku.
- Korelace by v průměru neměla klesat pod 0. Pokud klesá, uber Width nebo zvyš Mono Low.

## Lokální test (volitelné)

`cmake -S . -B build -DVOXSTACK_TESTS=ON && cmake --build build && ./build/VoxTest` – prožene všechny presety, sidechain, mono vstup a uložení stavu.

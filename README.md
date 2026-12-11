# MAEL76: 1176-stijl compressor (VST3)

Dit project bevat de plugin-broncode (DSP + interface van je MAEL76-design) en een script waarmee GitHub
de Windows-VST3 voor je bouwt. Je hoeft niets te installeren.

## Optie A: gratis laten bouwen door GitHub (aanbevolen, ca. 10 minuten)
1. Maak een gratis account op github.com en maak een nieuwe repository (bijv. `mael76`, mag private).
2. Upload de INHOUD van deze map (Source, CMakeLists.txt, .github, README.md). Let op: de map `.github` moet mee.
   Op de GitHub-pagina: "Add file" > "Upload files", sleep alles erin, "Commit changes".
   Komt `.github` er niet mee (verborgen map)? Kies dan "Add file" > "Create new file", typ als naam
   `.github/workflows/build.yml` en plak de inhoud van het bestand `build.yml` uit deze zip.
3. Ga naar het tabblad **Actions**. Het script "Build MAEL76 VST3 (Windows)" start vanzelf
   (anders: klik erop > "Run workflow"). Het duurt ongeveer 5 tot 10 minuten.
4. Klik op de afgeronde run en download onderaan bij **Artifacts** het bestand `MAEL76-vst3-windows`.
5. Pak het uit. Je krijgt een map `MAEL76.vst3`. Kopieer die hele map naar
   `C:\Program Files\Common Files\VST3\` en scan opnieuw in REAPER.

Als de build rood wordt: open de run, kopieer de foutmelding (de regels met "error") en stuur die naar mij.
Ik pas de code dan aan. Ik kon de build hier zelf niet draaien, dus een eerste compilatiefout is mogelijk.

## Optie B: zelf bouwen
Installeer Visual Studio 2022 (Desktop development with C++) en CMake, en voer uit in deze map:

    cmake -B build
    cmake --build build --config Release --target MAEL76_VST3

Resultaat: `build\MAEL76_artefacts\Release\VST3\MAEL76.vst3`

## Wat er nu in zit (versie 2, gemeten aan 499 renders van jouw UAD-plugin)
- Input- en outputknop volgen het echte verloop (41 meetpunten per knop). De output is een zuivere versterker na de compressie.
- Compressiecurve per ratio (4, 8, 12, 20) als meettabel, tot 22 dB internal gain en 40 dB gain reduction.
- Attack en release op alle standen 1 tot 7 (ertussen geinterpoleerd), drie parallelle stadia (snel, middel, traag).
- Detector afgesteld op echt materiaal (drums, bas, spraak).
- Harmonische vervorming: twee niet-lineaire punten (voor en na de compressie) en een harde begrenzing op 0 dBFS, zoals de UAD zelf doet.
- Geen ruis, brom of DC: de UAD voegt ook niets toe bij stilte.
- Stereo-linked detectie (gedeelde detector voor links en rechts).

## Nauwkeurigheid (gemeten tegen de UAD, niet-geziene data)
- Muziekmateriaal: gain reduction gemiddeld 1,2 dB rms afwijking (95% van de blokken binnen 2,4 dB).
- Attack/release-stappen bij ratio 4: 0,9 dB (attack) en 0,5 dB (release) rms; bij ratio 8, 12 en 20 ongeveer 1,4 tot 1,7 dB (attack).
- Knoppen: input/output op 0,00 dB na (tabel).
- Harmonischen: ongeveer 5 dB rms afwijking op niveaus rond -45 tot -70 dBc.

## Wat nog NIET exact is
- Stereo-linking is een aanname (niet gemeten).
- Eerste milliseconde van de attack en de allersnelste attack bij hoge ratio's.
- Vervorming bij zeer lage frequenties (rond 60 Hz) en de exacte harmonische vorm.
- Geen oversampling; knopbewegingen worden per blok toegepast (geen gladstrijken).
- De VU-meter-uitslag (GR en +4/+6/+8) en het lettertype zijn mijn invulling.

## Licentie
JUCE is gratis voor persoonlijk/open-source gebruik; verkoop of verspreiding van de plugin vraagt
een JUCE-licentie (zie juce.com/juce-8-licence).

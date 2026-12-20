9 questions de compréhension
1. Quel est le rôle respectif de PlatformIO et de Wokwi ?
- PlatformIO : c'est un environnement de développement qui permet d'écrire, compiler et téléverser le code sur une carte électronique comme l'ESP32.
- Wokwi : c'est un simulateur électronique qui permet de simuler le fonctionnement du circuit et de tester le programme sans avoir besoin du matériel physique.
2. Quel fichier configure la carte cible et quel fichier décrit le câblage ?
- platformio.ini : configure la carte cible (ESP32), l'environnement de développement et les paramètres de compilation.
- diagram.json : décrit le circuit électronique, notamment les composants utilisés et leurs connexions (LED, résistances, broches GPIO, etc.).
3. Pourquoi faut-il recompiler après une modification de src/main.cpp avant de relancer Wokwi ?

Parce que Wokwi exécute le programme compilé, et non directement le code source C++.

Après une modification de src/main.cpp, il faut exécuter pio run pour générer une nouvelle version du fichier binaire contenant les dernières modifications.

4. Que se passerait-il si l'on lançait Wokwi: Start Simulator avant d'avoir exécuté pio run ? Pourquoi ?

Wokwi pourrait :
- Ne pas trouver le fichier binaire nécessaire à la simulation.
- Ou utiliser une ancienne version du programme compilé.
Cela se produit parce que pio run est l'étape qui compile le code source et génère le fichier exécutable utilisé par le simulateur.

5. Pourquoi place-t-on une résistance de 220 Ω en série avec la LED ?

La résistance permet de limiter le courant électrique qui traverse la LED.

Sans cette résistance, un courant trop élevé pourrait endommager ou détruire la LED et potentiellement la broche GPIO de l'ESP32.
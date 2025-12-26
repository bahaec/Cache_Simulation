# Projektbericht: Cache Simulation und Analyse/Cacheassoziativität

## Aufgabenstellung
Wir simulieren zwei Cache-Typen, direkt und vierfach assoziativ, unterstützt von einem Write-through-Cache und Hauptspeicher. Nutzerinteraktionen erfolgen über CSV-Eingaben, wobei zwischen den Strategien LRU, FIFO und LFU gewählt werden kann. Ergebnisse sind in Result dokumentiert und zusätzlich in simulation_details.txt detailliert.

## Literaturrecherche
Moderne CPUs bevorzugen meist set-assoziative Caches. Trotzdem sind direkt zugeordnete Caches, wie der im "Cache"-Modus verwendete MCDRAM des Intel Xeon Phi Knights Landing mit 64-Byte-Zeilen und 16 GB Kapazität, relevant für Anwendungen, die schnellen Zugriff erfordern. Dieser kombiniert Eigenschaften von Caches und Hauptspeicher zur Leistungssteigerung. Ein Beispiel für einen vierfach assoziativen Cache ist der Level-1-Cache der AMD Bulldozer-Familie mit 16 kB Größe und 64 Bytes Zeilengröße, typisch mit einer Cache-Latenz von 1 ns. Die Speicherlatenz kann variieren, beispielsweise zeigt ein Intel 12. Gen Core i9-12900K bei Nutzung von DDR4-Speicher eine Latenz von ca. 92,8 Nanosekunden.

## Methodik
Getestet werden die Algorithmen BFS(Breitensuche in Graphen) und Matrixmultiplikation, die Simulationsergebnisse werden über eine Trace-Datei und simulation_details.txt verifiziert.

## Ergebnisse
Der 4-Way Level-1-Cache der AMD Bulldozer-Familie zeigt bei LRU die besten Leistungen, während LFU am schlechtesten abschnitt:
- *LRU*:
  - *Matrix_mul*: cycles: 26564586 | misses: 470 | hits: 504631
  - *BFS*: cycles: 20759791 | misses: 20000 | hits: 279996 
- *LFU*:
  - *Matrix_mul*: cycles: 27385890 | misses: 8766 | hits: 496335
  - *BFS*: cycles: 28712659 | misses: 100332 | hits: 199664
- *FIFO*:
  - *Matrix_mul*: cycles: 26591514 | misses: 742 | hits: 504359
  - *BFS*: cycles: 20794639 | misses: 20352 | hits: 279644
LRU zeigt die besten und LFU die schlechtesten Leistungen.

## Beitrag der Teilnehmenden
PS: Alle Mitglieder haben alle Teile des Projekts untersucht und mehrmals verbessert. Unten steht eine grobe Schätzung, wo der meiste Aufwand von jedem Mitglied war.
- Baha Eddine Chikhi: Simulationslogik/ Ersetzungsstrategien/ Vortragsfolien
- Hedi Chehaider: Eingabe(Parsen von CSV Dateien)/ Makefile/ Testen/ BFS Algorithmus
- Mohamed Aziz Issaoui: Literaturrecherche/ Parsen von Optionen/ Readme/ Matrix-Multiplikation Algorithmus

## Fazit
Das Projekt verdeutlicht die Bedeutung der Cache-Konfiguration und Ersetzungsstrategien zur Leistungsoptimierung.

## Ressourcen und Links
- [Intel Xeon Phi MCDRAM](https://insidehpc.com/2017/03/intel-xeon-phi-memory-mode-programming-mcdram-nutshell/)
- [AMD Bulldozer-Familie](https://www.extremetech.com/extreme/188776-how-l1-and-l2-cpu-caches-work-and-why-theyre-an-essential-part-of-modern-chips)
- [Intel 12. Gen Core i9-12900K Spezifikationen](https://www.intel.fr/content/www/fr/fr/products/sku/134599/intel-core-i912900k-processor-30m-cache-up-to-5-20-ghz/specifications.html)
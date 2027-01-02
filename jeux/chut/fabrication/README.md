# Fabriquer la maison, celle qui marche et les mains

Chaque forme est écrite en Python. Il faut NumPy, SciPy, scikit-image, Pillow et un compilateur C++ ; la chemise et la réduction des pièces demandent aussi [Blender](https://www.blender.org/).

```sh
mkdir -p .fabrication/maison
(cd fabrication/maison-muette && python3 plan.py && python3 faire.py && python3 ranger_lieu.py)
fabrication/rodeur/fabriquer.sh
(cd fabrication/tenus && mkdir -p sorties/bin && c++ -O3 -std=c++17 -pthread creux.cpp -o sorties/bin/creux && python3 fabriquer.py)
```

Les commandes se lancent depuis `jeux/chut` et réécrivent les fichiers de `chut/maison`.

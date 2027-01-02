// Hertz, secondes pour perdre 60 dB, force au départ. Relevé dans de vraies prises CC0 par outils/etabli/essais/son_relever.py.
// Enclume : Lokomo de 100 kg, freesound 386102 et 386105, notes ×2,15 pour une petite de 5,5 kg (rapport supposé), durées ×1,6 au plus 1,9 s.
constexpr Relevee ENCLUME[] = {{3264, .72f, .80f}, {3522, 1.2f, .32f}, {4233, .8f, .66f}, {6788, .45f, .72f}, {7100, .6f, .16f}, {8013, .64f, .68f}, {8742, .64f, .17f}, {9763, .6f, .22f}, {10632, .9f, .38f}, {11496, 1.9f, .48f}, {12958, 1.3f, .17f}, {14532, 1.4f, .12f}};
// Brique : Brick Drop, archive.org. La pièce où elle tombe rallonge tout : durées ramenées à celles de la terre cuite (supposé).
constexpr Relevee BRIQUE[] = {{533, .045f, .10f}, {970, .055f, .50f}, {1090, .06f, .85f}, {1251, .055f, .8f}, {1420, .05f, .8f}, {1860, .045f, .75f}, {2640, .03f, .12f}, {3700, .03f, .5f}, {4893, .025f, .15f}, {6300, .02f, .5f}};
// Bocal : freesound 235497, tapé de l'ongle ; aigus relevés d'après les verres cognés au métal (Glass Ding, archive.org).
constexpr Relevee BOCAL[] = {{2127, .19f, .14f}, {2479, .24f, .44f}, {2528, .26f, .30f}, {2886, .24f, .55f}, {3460, .22f, .38f}, {4031, .20f, .48f}, {5587, .24f, .55f}, {5971, .18f, .35f}, {7046, .17f, .60f}, {7550, .15f, .60f}, {9300, .12f, .42f}, {11200, .10f, .30f}, {13900, .08f, .16f}};
// Boîte : fer-blanc posé et cogné, Can Tin (archive.org) et freesound 340490, durées sans la pièce.
constexpr Relevee BOITE[] = {{302, .09f, .30f}, {404, .12f, .45f}, {604, .13f, .55f}, {850, .20f, .8f}, {1008, .20f, .75f}, {1075, .19f, .8f}, {1470, .24f, .7f}, {2060, .20f, .55f}, {2790, .16f, .5f}, {3620, .14f, .45f}, {4810, .11f, .4f}, {5900, .10f, .32f}, {7240, .11f, .4f}, {7760, .09f, .35f}, {9700, .07f, .2f}, {12750, .05f, .15f}};

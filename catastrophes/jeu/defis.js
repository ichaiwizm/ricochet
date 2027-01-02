// Pour créer un défi, copie une entrée et change son identifiant, son nom et ses objectifs.
export default [
  {
    "id": "premier-caillou",
    "nom": "Premier caillou",
    "dit": "Fais tomber la tour rouge.",
    "fleaux": [
      "meteore"
    ],
    "coups": 5,
    "regard": {
      "nom": "tour"
    },
    "but": [
      {
        "tombe": {
          "nom": "tour"
        }
      }
    ],
    "etoiles": [
      {
        "coups": 2
      },
      {
        "coups": 1
      }
    ]
  },
  {
    "id": "trois-toits",
    "nom": "Trois toits",
    "dit": "Trois maisons à terre, deux météores.",
    "fleaux": [
      "meteore"
    ],
    "coups": 2,
    "regard": {
      "genre": "maison"
    },
    "but": [
      {
        "tombe": {
          "genre": "maison"
        },
        "combien": 3
      }
    ],
    "etoiles": [
      {
        "chaine": 3
      },
      {
        "coups": 1
      }
    ]
  },
  {
    "id": "sans-la-mairie",
    "nom": "Pas la mairie",
    "dit": "L’horloge tombe, la mairie reste debout.",
    "fleaux": [
      "meteore",
      "foudre"
    ],
    "coups": 4,
    "regard": {
      "nom": "horloge"
    },
    "but": [
      {
        "tombe": {
          "nom": "horloge"
        }
      }
    ],
    "garde": [
      {
        "debout": {
          "nom": "mairie"
        }
      }
    ],
    "etoiles": [
      {
        "coups": 2
      },
      {
        "debout": {
          "nom": "ecole"
        }
      }
    ]
  },
  {
    "id": "ligne-de-vent",
    "nom": "Coup de vent",
    "dit": "Guide une tornade sur cinq immeubles.",
    "fleaux": [
      "tornade"
    ],
    "coups": 2,
    "regard": {
      "quartier": "centre"
    },
    "but": [
      {
        "tombe": {},
        "combien": 5
      }
    ],
    "etoiles": [
      {
        "coups": 1
      },
      {
        "chaine": 4
      }
    ]
  },
  {
    "id": "la-faille",
    "nom": "La faille",
    "dit": "Trace une faille : la tour et la ronde tombent.",
    "fleaux": [
      "seisme"
    ],
    "coups": 3,
    "regard": {
      "nom": "ronde"
    },
    "but": [
      {
        "tombe": {
          "nom": "tour"
        }
      },
      {
        "tombe": {
          "nom": "ronde"
        }
      }
    ],
    "etoiles": [
      {
        "coups": 2
      },
      {
        "coups": 1
      }
    ]
  },
  {
    "id": "dernier-train",
    "nom": "Dernier train",
    "dit": "La tour tombe, la gare reste debout.",
    "fleaux": [
      "meteore",
      "tornade",
      "seisme"
    ],
    "coups": 3,
    "regard": {
      "nom": "tour"
    },
    "but": [
      {
        "tombe": {
          "nom": "tour"
        }
      }
    ],
    "garde": [
      {
        "debout": {
          "nom": "gare"
        }
      }
    ],
    "etoiles": [
      {
        "debout": {
          "nom": [
            "mairie",
            "ecole"
          ]
        }
      },
      {
        "coups": 1
      }
    ]
  },
  {
    "id": "maree-haute",
    "nom": "Marée haute",
    "dit": "Une vague sur le port, le phare reste debout.",
    "fleaux": [
      "vague"
    ],
    "coups": 3,
    "oeil": [
      4,
      -6
    ],
    "regard": {
      "nom": "phare"
    },
    "but": [
      {
        "tombe": {
          "quartier": "port"
        },
        "combien": 3
      }
    ],
    "garde": [
      {
        "debout": {
          "nom": "phare"
        }
      }
    ],
    "etoiles": [
      {
        "coups": 2
      },
      {
        "coups": 1
      }
    ]
  },
  {
    "id": "orage-precis",
    "nom": "Orage précis",
    "dit": "Abats le château d’eau, garde l’école.",
    "fleaux": [
      "foudre",
      "meteore"
    ],
    "coups": 4,
    "regard": {
      "nom": "chateau-eau"
    },
    "but": [
      {
        "tombe": {
          "nom": "chateau-eau"
        }
      }
    ],
    "garde": [
      {
        "debout": {
          "nom": "ecole"
        }
      }
    ],
    "etoiles": [
      {
        "debout": {
          "genre": "maison",
          "quartier": "colline"
        }
      },
      {
        "coups": 2
      }
    ]
  },
  {
    "id": "dominos",
    "nom": "Dominos",
    "dit": "Quatre immeubles d’affilée, sans pause.",
    "fleaux": [
      "meteore",
      "averse",
      "tornade"
    ],
    "coups": 3,
    "regard": {
      "quartier": "vieille-ville"
    },
    "but": [
      {
        "chaine": 4
      }
    ],
    "etoiles": [
      {
        "chaine": 6
      },
      {
        "coups": 1
      }
    ]
  },
  {
    "id": "tout-plier",
    "nom": "Tout plier",
    "dit": "La moitié de la ville à terre.",
    "fleaux": [
      "meteore",
      "averse",
      "tornade",
      "foudre",
      "vague"
    ],
    "coups": 8,
    "regard": {
      "nom": "tour"
    },
    "but": [
      {
        "ruine": 0.5
      }
    ],
    "etoiles": [
      {
        "coups": 5
      },
      {
        "ruine": 0.8
      }
    ]
  }
];

// Pour créer un défi, copie une entrée, change son identifiant et ses objectifs,
// puis écris son nom et sa consigne sous le même identifiant dans chaque fichier de langues/.
export default [
  {
    "id": "premier-caillou",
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

"""Build the Supremacy Doragyurosu overlay from local Vita and GU data."""

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parents[1] / "tools"))
from frontier_monster import package_monster

TITLES = {
    "chS": ("霸种冥雷龙", "讨伐一头霸种冥雷龙"),
    "chT": ("霸種冥雷龍", "討伐一頭霸種冥雷龍"),
    "eng": ("Supremacy Doragyurosu", "Slay a Supremacy Doragyurosu"),
    "fre": ("Doragyurosu suprême", "Terrasser un Doragyurosu suprême"),
    "ger": ("Suprematie-Doragyurosu", "Erlege einen Suprematie-Doragyurosu"),
    "ita": ("Doragyurosu supremo", "Uccidi un Doragyurosu supremo"),
    "spa": ("Doragyurosu supremo", "Abate a un Doragyurosu supremo"),
}


if __name__ == "__main__":
    package_monster(ROOT, TITLES)

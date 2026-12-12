"""Register the FU G-rank armor stats and reference the native GU player models."""

MANIFEST = "table/equipment/armor/yama-tsukami.json"
MODELS = {1434: 237, 1435: 238}

PARTS = ("头盔", "胸甲", "腕甲", "腰甲", "护腿")
# Swordsmanship / Loading, Eating, Hunger, Paralysis / Para C+
SKILLS = (
    (2, 4, -3, 0),
    (2, 2, -2, 1),
    (1, 3, -2, 3),
    (3, 1, -2, 3),
    (3, 1, -2, 3),
)
RECIPES = (
    ((6018, 3), (6021, 1), (6024, 5), (1774, 1)),
    ((6018, 2), (6021, 2), (6023, 2), (1774, 1)),
    ((6021, 2), (6022, 3), (333, 3), (1774, 1)),
    ((6018, 2), (6021, 2), (6024, 3), (1774, 1)),
    ((6021, 1), (6022, 4), (442, 6), (1774, 1)),
)
UPGRADES = (
    ((351, 1),),
    ((352, 1),),
    ((352, 1), (6018, 2)),
    ((352, 1), (6021, 2)),
    ((352, 1), (6023, 1)),
)
SERIES = (
    (1434, "夜叉 真", True, (37, 123, 121, 2), (2, 2, 3, -2, -2),
     (126, 132, 138, 146, 154, 164)),
    (1435, "修罗 真", False, (67, 123, 121, 58), (4, 3, 5, -1, -1),
     (75, 79, 83, 88, 93, 99)),
)


def assemble(overlay):
    records = []
    for series, title, blade, trees, resistances, defense in SERIES:
        levels = [
            dict(defense=value, limit=idx >= 4,
                 upgrade_recipe=dict(materials=UPGRADES[idx]))
            for idx, value in enumerate(defense[:-1])
        ]
        levels.append(dict(defense=defense[-1], limit=True))
        for part, label in enumerate(PARTS):
            record = dict(
                id=series, part=part, name=f"{title}【{label}】", slots=2,
                details="使用浮岳龙素材制作的" + ("剑士防具。" if blade else "射手防具。"),
                skills=[[tree, pts] for tree, pts in zip(trees, SKILLS[part]) if pts],
                forge_recipe=dict(materials=RECIPES[part], keys=[2, 0, 0, 0]),
            )
            if part == 0:
                # A native model ID with no resource overrides keeps the GU ARC,
                # chain and model lookup intact for both the old and new series.
                record.update(
                    sort_id=series, model_id=MODELS[series], rarity=9, price=12540,
                    male_wearable=True, female_wearable=True,
                    blade_wearable=blade, gunner_wearable=not blade,
                    resistances=resistances, levels=levels, symbol_color=1,
                    male_color=[0, 0, 41], female_color=[0, 0, 41],
                    male_sound=[11, 0, 0], female_sound=[11, 0, 0],
                )
            records.append(record)
    overlay.json(MANIFEST, dict(equipments=records))
    return MODELS

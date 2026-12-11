# 边境地图

MHGU 1.4 的边境地图共用一个 `frontier_maps.nro` 和一个模组目录。插件通过 `mhgu_sdk::stage` 按 `MapId` 注册各张地图的名称和区域数，地图包提供地形、碰撞、营地设施、小地图及场地音频。

目前收录古迹 `m70`。0 区营地和 1 区战斗区分别来自 MHF-Z 的 `st460`、`st461`。新增地图在 `src/lib.rs` 的地图列表登记，并由 `package.py` 转换至同一个资源目录，按各自的 `MapId` 保存。

## 构建与安装

在仓库根目录运行，`MHGU_ROMFS` 指向含 `nativeNX` 的 GU RomFS，`MHFZ_DAT` 指向 MHF-Z 的 `dat`。

```sh
python3 plugins/mhgu-sdk-runtime/package.py
python3 plugins/frontier-maps/package.py "$MHGU_ROMFS" --dat "$MHFZ_DAT"
```

将 `plugins/frontier-maps/dist/frontier-maps/` 和 `plugins/mhgu-sdk-runtime/dist/mhgu-sdk/` 作为独立 Forge 模组启用。要游玩古迹讨伐任务，再启用提供该任务的内容模组。任务在 `questData.ext` 使用地图 ID `70`，并在任务清单中指定 `"required_map": 70`。

整合包用 `--include-frontier-maps` 加入 `3-frontier-maps/`。启用 `--include-howling-zinogre` 时会自动收入同一地图包。升级时用新版地图包替换此前安装的单地图模组。

## 验证

用 `plugins/mhgu-sdk-runtime/tests/verify_stage.py` 回放独立地图注册及原生资源读取。[极吼成品回放](../em108-howling-zinogre/tests/verify_identity.py) 验证场景资源、营地交互和任务依赖。碰撞、材质、场景动画和小地图转换细节见[场地转换工具](../../tools/mhfz-stage-port/README.md)。

set -eu
dst=${1:?target directory}
app=/zwrt/package/zx279131/luci-app-zx279131-pon
lang=usr/lib/lua/luci/i18n
menu=usr/share/luci/menu.d
mkdir -p "$dst/www" "$dst/$lang" "$dst/$menu"
cp -R /out/luci-ui/. "$dst/"
status="$dst/www/luci-static/resources/view/status/include"
mv "$status/10_system.js" "$status/10_d847_dualcore_v3.js"
if [ -f "$dst/usr/share/ucode/luci/template/themes/bootstrap/header.ut" ]; then
  patch -F0 -d "$dst" -p1 < /out/d847-luci-overlay.patch
fi
cp -R "$app/htdocs/." "$dst/www/"
cp "$app/root/$menu/luci-app-zx279131-pon.json" "$dst/$menu/"
/build/ow/staging_dir/hostpkg/bin/po2lmo "$app/po/zh_Hans/zx279131-pon.po" "$dst/$lang/zx279131-pon.zh-cn.lmo"
res="$dst/www/luci-static/resources"
python3 /out/pon-zh.py "$app/po/zh_Hans/zx279131-pon.po" "$dst"
sed -i 's/exited with code/退出码为/g;s/10G-EPON Asym (/10G-EPON 非对称 (/g;s/10G-EPON Sym (/10G-EPON 对称 (/g' "$res/zx279131-pon/api.js"
sed -i "s/execCommand copy failed/复制失败/g;s/'OK' : 'N\/A'/'正常' : '不可用'/g" "$res/view/zx279131-pon/diagnostics.js"
sed -i 's/Baseline Only/仅基础模式/g;s/G.988 Base /G.988 基础模式 /g;s/G.988 Extended/G.988 扩展模式/g' "$res/view/zx279131-pon/uplink_v4.js"

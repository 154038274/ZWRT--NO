#!/bin/bash
set -eo pipefail
export ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-
mkdir -p eth-test
cd eth-test
if test -f drivers/net/ethernet/zte/zx279131-eth.c
then mv drivers/net/ethernet/zte/zx279131-eth.c prev.c
fi
patch -p1 < /zwrt/target/linux/zx279131/patches-7.3/450*
patch -p1 < /out/d847-pp-integration.patch
if [ "${D847_IDM:-0}" = 1 ]; then
  patch -F0 -p1 < /out/idm-driver.patch
  cp /out/idm-*.h ../linux-7.3.10/drivers/net/ethernet/zte/
fi
if [ "${D847_TX_FAST:-0}" = 1 ]; then
  patch -F0 -p1 < /out/d847-tx-fast.patch
fi
if [ "${D847_L2_PROBE:-0}" = 1 ]; then
  test "${D847_IDM:-0}" = 1
  patch -F0 -p1 < /out/d847-l2-probe.patch
fi
if [ "${D847_RX_BATCH:-0}" = 1 ]; then
  patch -F0 -p1 < /out/d847-rx-batch.patch
fi
cp /out/d847-hwnat.h ../linux-7.3.10/drivers/net/ethernet/zte/d847-pp.h
if [ "${D847_DUALSTACK:-0}" = 1 ]; then
  test "${D847_IDM:-0}" = 1
  sed -i '1i#define D847_DUALSTACK 1' ../linux-7.3.10/drivers/net/ethernet/zte/d847-pp.h
fi
cp drivers/net/ethernet/zte/zx279131-eth.c ../linux-7.3.10/drivers/net/ethernet/zte/
cd ..
if [ "${D847_IDM:-0}" = 1 ]; then
  patch -d linux-7.3.10 -p1 -F0 < /out/idm-ft.patch
  trap 'patch -R -d linux-7.3.10 -p1 -F0 < /out/idm-ft.patch' EXIT
fi
make -C linux-7.3.10 -j6 Image 2>&1 | tee eth.log | tail -7
D847_HWNAT=1 bash /out/pack-radio.sh

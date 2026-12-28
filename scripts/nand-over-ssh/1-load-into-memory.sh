# SPDX-License-Identifier: MIT
exec >/tmp/ram.log 2>&1
set -e
R=/ram; mkdir -p $R; mountpoint -q $R || mount -t tmpfs -o size=1500m,mode=755 tmpfs $R
mkdir -p $R/img $R/proc $R/sys $R/dev $R/tmp $R/run/sshd $R/var/run/sshd $R/root $R/mnt $R/usr/sbin $R/usr/bin $R/var/log $R/home/rock $R/var/empty
cp -a /bin /sbin /lib /etc $R/
for t in sshd; do cp -aL /usr/sbin/$t $R/usr/sbin/; done
for t in sha256sum ssh-keygen gzip head tail cut tee nohup env id od stat find awk du tr sort wc seq setsid test expr basename dirname timeout free uptime; do p=$(command -v $t || true); case "$p" in /*) ;; *) continue;; esac; mkdir -p $R$(dirname $p) && cp -aL $p $R$p; done
for b in $R/bin/* $R/sbin/* $R/usr/bin/* $R/usr/sbin/*; do ldd $b 2>/dev/null | grep -o '/[^ ]*' ; done | sort -u | while read l; do case $l in /ram*) continue;; esac; [ -e $R$l ] || { mkdir -p $R$(dirname $l); cp -aL $l $R$l; }; done
cp -aL /usr/lib/arm-linux-gnueabihf/libnss* /usr/lib/arm-linux-gnueabihf/libck-connector* $R/usr/lib/arm-linux-gnueabihf/ 2>/dev/null || true
echo "tools copied: $(du -sm $R | cut -f1) MB"
I=/srv/rabian/root.img; C=478674944
for i in 0 1 2 3; do ( dd if=$I bs=1M iflag=skip_bytes,count_bytes skip=$((i*C)) count=$C 2>/dev/null | gzip -1 > $R/img/p$i.gz ) & done; wait
ls -l $R/img; free -m | head -2
echo "verify: $(for i in 0 1 2 3; do gzip -dc $R/img/p$i.gz; done | sha256sum | cut -d' ' -f1)"
echo RAMDONE

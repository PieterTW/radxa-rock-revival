# SPDX-License-Identifier: MIT
set -e
R=/ram; mkdir -p $R/root/.ssh $R/dev/pts; chmod 700 $R/root $R/root/.ssh; cp /tmp/ramkey.pub $R/root/.ssh/authorized_keys; chmod 600 $R/root/.ssh/authorized_keys; chown -R root:root $R/root
find $R/usr/sbin $R/usr/bin $R/sbin $R/bin -type f | while read b; do ldd $b 2>/dev/null; done | awk '{for(i=1;i<=NF;i++) if($i ~ /^\//) print $i}' | grep -v '^/ram' | sort -u > /tmp/libs.txt
while read l; do l=${l%:}; if [ ! -e $R$l ] && [ -e $l ]; then mkdir -p $R$(dirname $l); cp -L $l $R$l; echo "added $l"; fi; done < /tmp/libs.txt
for m in proc sys dev dev/pts; do mountpoint -q $R/$m || mount --bind /$m $R/$m; done
mkdir -p $R/run/sshd $R/var/run/sshd; chmod 755 $R/var/run/sshd $R/run/sshd
pkill -f 'sshd -p 2222' 2>/dev/null || true
chroot $R /usr/sbin/sshd -p 2222 -o UsePAM=no -o PermitRootLogin=yes -o PasswordAuthentication=no -o PidFile=/run/sshd2.pid -o UseDNS=no -E /tmp/sshd.log
echo "sshd started"

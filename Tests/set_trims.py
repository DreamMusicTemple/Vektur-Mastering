# Runs the scan and writes level trims into the algorithm table (target: wet 2 dB below dry on programme material).
import re,subprocess,sys
out=subprocess.run([sys.argv[1]],capture_output=True,text=True).stdout.splitlines()[1:]; p='Core/ReverbAlgorithms.hpp'; s=open(p).read()
for l in out:
    n,t=l[:20].strip(),float(l[20:28])-2
    if n in('Infinite Reverb','Freeze'): t=min(t,3)      # these build up by design
    s=re.sub(r'(\{"%s",.*?, )(-?[\d.]+f?)(, \{)'%re.escape(n),lambda m:m[1]+('%.1ff'%t)+m[3],s,count=1)
open(p,'w').write(s); print('\n'.join(l[:44] for l in out if False))

# The single-exe installer's list: copies each pack of a release folder to an asset named by its hash,
# and writes components.txt (<sha256> <size> <local name> <asset>) beside them. Sign it with:
#   build-sign\ansign.exe sign <key> components <out>\components.txt - <out>\components.sig
# then upload everything in <out> to the "resources" release (--clobber for components.txt/.sig).
#   python tools/make_components.py <release folder> <out>
import hashlib, os, shutil, sys

release, out = sys.argv[1:3]
os.makedirs(out)
lines = []
for name in sorted(os.listdir(release)):
    if not name.endswith('.ankhcore'):
        continue
    path = os.path.join(release, name)
    sha = hashlib.sha256(open(path, 'rb').read()).hexdigest()
    asset = '%s-%s.ankhcore' % (name[:-len('.ankhcore')].lower(), sha[:8])
    shutil.copy(path, os.path.join(out, asset))
    lines.append('%s %d %s %s' % (sha, os.path.getsize(path), name, asset))
open(os.path.join(out, 'components.txt'), 'w', newline='\n').write('\n'.join(lines) + '\n')
print('\n'.join(lines))

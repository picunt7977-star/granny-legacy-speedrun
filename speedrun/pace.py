"""Rebuild per-seed pace references before launch, without changing run history."""
from pathlib import Path
import re,sys,os,tempfile
def ms(t):
    m,s=re.split(':',t)
    a,b=s.split('.')
    return int(m)*60000+int(a)*1000+int(b.ljust(3,'0')[:3])
def collect(lines, golds=None):
    best={}
    for line in lines:
        head,sep,body=line.partition('|')
        if not sep:continue
        row=re.search(r'(\d+:\d\d\.\d{2,3})\s+(Door|Car|Sewer|Robot)\s+1\.(\d+)(\+Extras)?\s+(\w+)\s+seed (-?\d+)\b',head)
        if not row:continue
        total,route,ver,extra,diff,seed=row.groups()
        total=ms(total)
        cat='v1.'+ver+('_extras' if extra else '')+'_'+diff+('_glitched' if 'Glitches' in head else '')+'_'+seed
        items=[]
        for entry in body.split(','):
            m=re.fullmatch(r'(\d+:\d\d\.\d{2,3})\s+([A-Za-z0-9 ._-]{1,31})',entry.strip())
            if not m:break
            t=ms(m[1])
            if t>total or (items and t<items[-1][0]):break
            items.append((t,m[2]))
        else:
            if not 0<len(items)<=24:continue
            if golds is not None:
                identity=(cat+'_'+route,tuple(name for _,name in items))
                times=[0]+[t for t,_ in items]+[total]
                parts=[b-a for a,b in zip(times,times[1:])]
                prev=golds.setdefault(identity,parts)
                golds[identity]=list(map(min,prev,parts))
            for key in (cat+'_Auto',cat+'_'+route):
                if key not in best or total<best[key][0]:best[key]=(total,route,items)
    return best
def refresh(game):
    src=game/'runs.txt'
    if not src.is_file():return
    golds={}
    with src.open(encoding='utf-8',errors='replace') as f:best=collect(f,golds)
    data=''
    for key,(total,route,items) in best.items():
        data+=f'[{key}]\nfinish={total}\nexit={route}\nn={len(items)}\n'
        for i,(t,name) in enumerate(items,1):data+=f'{i}={t}|{name}\n'
        route_key=key.rsplit('_',1)[0]+'_'+route
        segments=golds[route_key,tuple(name for _,name in items)]
        for i,duration in enumerate(segments):data+=f'g{i}={duration}\n'
    path=game/'pace-v4.ini'
    if path.exists() and path.read_text()==data:return
    with tempfile.NamedTemporaryFile(mode='w',dir=game,delete=False) as out:out.write(data)
    os.replace(out.name,path)

def report(game):
    """Show the largest opportunity in each seed's fastest route."""
    golds={}
    with (game/'runs.txt').open(encoding='utf-8',errors='replace') as f:
        best=collect(f,golds)
    for key,(total,route,items) in sorted(best.items()):
        if key.endswith('_Auto'):continue
        names=tuple(name for _,name in items)
        gold=golds[key,names]
        times=[0]+[t for t,_ in items]+[total]
        losses=[b-a-g for a,b,g in zip(times,times[1:],gold)]
        i=losses.index(max(losses))
        labels=('Старт',)+names+('Финиш',)
        print(f'{key}   Рекорд {total/1000:.3f} с   Сумма лучших {sum(gold)/1000:.3f} с')
        if losses[i]:
            print(f'  {labels[i]} → {labels[i+1]}   можно отыграть {losses[i]/1000:.3f} с')
        else:
            print('  Все отрезки совпадают с лучшими в истории.')
    if not best:print('Нет завершённых забегов со сплитами.')

if __name__=='__main__':
    game=Path(sys.argv[1])
    if '--report' in sys.argv:
        if not (game/'runs.txt').exists():sys.exit('Сначала заверши забег со сплитами.')
        report(game)
    else:refresh(game)

"""One private shared frame, local MPRIS, optional LRCLIB synchronized lyrics."""
from pathlib import Path
from functools import lru_cache
from concurrent.futures import ThreadPoolExecutor
from urllib.parse import urlsplit,unquote,urlencode
import os,sys,struct,time,re,json,io,bisect,mmap,configparser,subprocess
import requests,gi
gi.require_version("Playerctl","2.0")
from gi.repository import GLib,Playerctl as P
from PIL import Image,ImageFont,ImageDraw,ImageOps
W,H,S=384,96,2
TABLE=64+4*W*H
SIZE=TABLE+48*16
STATE=Path("granny-dock.bin")
CMD=Path("granny-media.cmd")
stamp=re.compile(r'\[(\d{1,3}):(\d{1,2})(?:[.:](\d{1,3}))?\]')
class Timed(str):
    def __new__(cls,text,words):
        obj=super().__new__(cls,text)
        obj.words=tuple(words)
        return obj

def tagms(tag):
    return int(tag[1])*60000+int(tag[2])*1000+int((tag[3] or '').ljust(3,'0'))

def parse_lrc(text):
    lines=[]
    offset=re.search(r'\[offset:([+-]?\d+)\]',text,re.I)
    adjust=int(offset[1]) if offset else 0
    marks=re.compile(r'<(\d{1,3}):(\d{1,2})(?:[.:](\d{1,3}))?>')
    for line in text.splitlines():
        tags=list(stamp.finditer(line))
        if not tags:continue
        body=line[tags[-1].end():].strip()
        for tag in tags:
            ms=tagms(tag)-adjust
            tokens=[]
            start=ms
            cursor=0
            for mark in marks.finditer(body):
                end=tagms(mark)-adjust+tagms(tag)-tagms(tags[0])
                part=body[cursor:mark.start()].strip()
                if part:tokens.append((start,end,part))
                cursor=mark.end()
                start=end
            if cursor and body[cursor:].strip():tokens.append((start,0,body[cursor:].strip()))
            value=Timed(' '.join(t[2] for t in tokens),tokens) if tokens else body[:400]
            lines.append((ms,value))
    return sorted(lines,key=lambda row:row[0])

def yrc(text,relative=False):
    lines=[]
    for row in text.splitlines():
        header=re.match(r'\[(\d+),(\d+)\]',row)
        if not header:continue
        ms=int(header[1])
        words=[]
        for t,d,w in re.findall(r'\((\d+),(\d+),\d+\)([^()]*)',row):
            start=int(t)+(ms if relative else 0)
            if w.strip():words.append((start,start+int(d),w.strip()))
        if words:lines.append((ms,Timed(' '.join(w[2] for w in words),words)))
    return sorted(lines,key=lambda l:l[0])

def inferred_words(text,start,end):
    parts=text.split()
    if not parts or end<=start or not any(c.isalnum() for c in text):return []
    weights=[]
    for part in parts:
        syllables=len(re.findall(r'[аеёиоуыэюя]|[aeiouyà-öø-ÿ]+',part.casefold()))
        weight=max(1,syllables)+min(len(part),14)*.05
        if part[-1] in ',;:!?….' :weight+=.48
        if not any(c.isalnum() for c in part):weight=.2
        weights.append(weight)
    # A long instrumental break should not stretch a few words over many seconds.
    span=min(end-start,max(1600,round(sum(weights)*610)))
    scale=span/sum(weights)
    out=[];elapsed=0
    for part,w in zip(parts,weights):
        a=start+round(elapsed*scale)
        elapsed+=w
        out.append((a,start+round(elapsed*scale),part))
    return out

def wrap_words(tokens):
    rows=[[]]
    for token in tokens:
        row=rows[-1]
        if row and font(13).getlength(' '.join(t[2] for t in row)+' '+token[2])>280*S:
            rows.append([])
        rows[-1].append(token)
    return rows

def pages(lines,total):
    out=[]
    for i,(start,line) in enumerate(lines):
        end=lines[i+1][0] if i+1<len(lines) else total or start+6000
        tokens=getattr(line,'words',None) or inferred_words(line,start,end)
        if not tokens:
            out.append((start,line))
            continue
        fixed=[]
        for j,(a,b,w) in enumerate(tokens):
            limit=tokens[j+1][0] if j+1<len(tokens) else end
            fixed.append((a,min(b or limit,limit),shorten(w,font(13),279)))
        rows=wrap_words(fixed)
        for k in range(0,len(rows),2):
            chunk=[v for row in rows[k:k+2] for v in row]
            out.append((start if k==0 else chunk[0][0],Timed(' '.join(t[2] for t in chunk),chunk)))
    return sorted(out,key=lambda item:item[0])

def word_table(line):
    tokens=getattr(line,'words',())
    if not tokens:return []
    out=[]
    for row_id,row in enumerate(wrap_words(tokens)[:2]):
        prefix=''
        for start,end,word in row:
            if prefix:prefix+=' '
            left=round(font(13).getlength(prefix)/S)+1
            prefix+=word
            right=round(font(13).getlength(prefix)/S)+3
            if max(0,start)<end and left<right<=286:
                out.append((max(0,start),min(360000000,end),left | (row_id<<16),right))
    return out[:48]

def lyric_at(lines,ms):
    idx=bisect.bisect_right(lines,ms,key=lambda x:x[0])-1
    return lines[idx][1] if idx>=0 else ''
def local_file(uri):
    u=urlsplit(uri)
    if u.scheme=='file' and u.netloc in ('','localhost'):
        p=Path(unquote(u.path))
        if p.is_absolute() and p.is_file():return p
def download(url,limit):
    with requests.get(url,timeout=(3,5),stream=True,headers={'User-Agent':'GrannyLegacyHUD/3.1 (Linux MPRIS)'}) as r:
        r.raise_for_status()
        data=bytearray()
        for chunk in r.iter_content(32768):
            if len(data)+len(chunk)>limit:raise ValueError('oversize')
            data.extend(chunk)
        return data
def note(event):
    print("lyrics:",event,file=sys.stderr,flush=True)

def norm(s):
    return re.sub(r'[\W_]+','',str(s).casefold().replace('ё','е'))

def names(raw):
    return [s.strip() for s in re.split(r'\s*(?:,|;|\s+&\s+|\s+[xх]\s+|\s+feat\.?\s+|\s+ft\.?\s+)\s*',raw,flags=re.I) if s.strip()]

def clean(title,artist):
    t=re.sub(r'\s*[\[(](?:official|lyrics?|audio|video|клип|текст|feat\.?|ft\.?)\b[^\])]*[\])]','',title,flags=re.I).strip()
    a=re.sub(r'\s*(?:-\s*topic|vevo|official)\s*$','',artist,flags=re.I).strip()
    pieces=re.split(r'\s+[-–—]\s+',t,maxsplit=1)
    if len(pieces)==2 and (not a or norm(pieces[0]) in {norm(n) for n in names(a)} or norm(pieces[0])==norm(a)):
        a,t=pieces
    return t.strip(),a.strip()

def estimate(text,seconds):
    rows=[r.strip()[:400] for r in text.splitlines() if r.strip() and not r.strip().startswith('[')]
    if not rows:return []
    step=(seconds*1000/len(rows)) if seconds else 4500
    return [(int(i*step),row) for i,row in enumerate(rows)]

def decode_lrc(p):
    data=p.read_bytes()
    for enc in ('utf-8-sig','utf-16' if data.startswith((b'\xff\xfe',b'\xfe\xff')) else 'cp1251'):
        try:return data.decode(enc)
        except UnicodeError:pass
    return ''

def request_json(endpoint,params):
    try:
        return json.loads(download(endpoint+'?'+urlencode(params),3000000))
    except requests.HTTPError as e:
        if e.response is not None and e.response.status_code==404:return {}
        note('HTTP '+str(e.response.status_code if e.response is not None else 'error'))
    except Exception as e:
        note(type(e).__name__)
    return None

def compatible(seconds,duration):
    try:return not seconds or not duration or abs(float(duration)-seconds)<=5
    except (ValueError,TypeError):return False

def lookup(title,artist,album,seconds,uri,embedded,online):
    plain=''
    if embedded:
        lines=parse_lrc(embedded)
        if lines:return lines,'metadata'
        if '\n' in embedded:plain=embedded
    try:
        f=local_file(uri)
        if f:
            for ext in ('.lrc','.LRC'):
                p=f.with_suffix(ext)
                if p.is_file() and p.stat().st_size<512000:
                    text=decode_lrc(p)
                    lines=parse_lrc(text)
                    if lines:return lines,'local LRC'
                    if '[' not in text:plain=text
    except (OSError,ValueError):pass
    title,artist=clean(title,artist)
    if online and title and seconds<=3600:
        artists=names(artist)
        wanted={norm(a) for a in artists if norm(a)}
        def match(a):
            return not wanted or norm(artist)==norm(a) or bool(wanted.intersection(norm(x) for x in names(a)))
        q={'track_name':title}
        if artists:q['artist_name']=artists[0]
        if seconds:q['duration']=seconds
        if album:q['album_name']=album
        got=request_json('https://lrclib.net/api/get',q) if artists else {}
        def accept(row):
            nonlocal plain
            if not isinstance(row,dict) or not compatible(seconds,row.get('duration')):return []
            if row.get('trackName') and norm(clean(row['trackName'],'_')[0])!=norm(title):return []
            if row.get('artistName') and not match(row['artistName']):return []
            plain=plain or row.get('plainLyrics') or ''
            return parse_lrc(row.get('syncedLyrics') or '')
        lines=accept(got)
        if lines:return lines,'LRCLIB'
        if got is not None:
            for a in list(dict.fromkeys(artists[:2]+[''])):
                query={'track_name':title}
                if a:query['artist_name']=a
                results=request_json('https://lrclib.net/api/search',query)
                if results is None:break
                if isinstance(results,list):
                    for row in results:
                        lines=accept(row)
                        if lines:return lines,'LRCLIB search'
        if artists:
            base='https://music.163.com/api/'
            result=request_json(base+'search/get',{'s':artists[0]+' '+title,'type':1,'limit':10})
            if isinstance(result,dict):
                for song in (result.get('result') or {}).get('songs') or []:
                    if norm(song.get('name',''))!=norm(title):continue
                    if not any(match(a.get('name','')) for a in song.get('artists') or []):continue
                    if not compatible(seconds,(song.get('duration') or 0)/1000):continue
                    data=request_json(base+'song/lyric',{'id':song.get('id'),'lv':1,'kv':1,'tv':-1})
                    if isinstance(data,dict):
                        for kind in ('yrc','klyric'):
                            rows=yrc((data.get(kind) or {}).get('lyric') or '',kind=='klyric')
                            if rows:return rows,'NetEase words'
                        text=(data.get('lrc') or {}).get('lyric') or ''
                        lines=[(t,w) for t,w in parse_lrc(text) if not re.match(r'^\s*(作词|作曲|编曲)\s*[:：]',w)]
                        if lines:return lines,'NetEase'
                    break
    if plain:return [(t,'≈ '+w) for t,w in estimate(plain,seconds)],'estimated'
    return [],'unavailable' if online else 'offline'

_cache={}
def lyrics(title,artist,album,seconds,uri,embedded,online):
    key=(title,artist,album,seconds,uri,embedded,online)
    if key in _cache:return _cache[key]
    try:
        lines,source=lookup(*key)
        lines=pages(lines,seconds*1000)
        if not any(w for _,w in lines):lines=[]
        note(source+' rows='+str(len(lines))+' timed='+str(sum(bool(getattr(v,'words',None)) for _,v in lines)))
        if lines:
            if len(_cache)>=24:_cache.pop(next(iter(_cache)))
            _cache[key]=lines
        return lines
    except Exception as e:
        note(type(e).__name__)
        return []

@lru_cache(maxsize=12)
def cover(url,uri,title):
    for source in (url,uri):
        if not source:continue
        try:
            p=local_file(source)
            if source==url and p and p.stat().st_size<=10000000:raw=p.read_bytes()
            elif source==url and urlsplit(url).scheme=='https':raw=download(url,10000000)
            elif source==uri and p and p.suffix.lower() in ('.flac','.mp3','.m4a','.opus','.ogg','.aac'):
                raw=subprocess.run(['ffmpeg','-nostdin','-v','error','-protocol_whitelist','file,pipe','-i',str(p),'-map','0:v:0','-frames:v','1','-vf','scale=128:128','-f','image2pipe','-vcodec','png','-'],capture_output=True,timeout=4).stdout
            else:continue
            with Image.open(io.BytesIO(raw)) as img:
                if img.width*img.height>24000000:continue
                img.draft('RGB',(192,192))
                return ImageOps.fit(ImageOps.exif_transpose(img).convert('RGB'),(104,104),Image.Resampling.LANCZOS)
        except Exception:continue
    return None

@lru_cache(maxsize=24)
def font(size,weight='Medium'):
    try:return ImageFont.truetype('/usr/share/fonts/noto/NotoSans-'+weight+'.ttf',size*S)
    except OSError:return ImageFont.truetype('DejaVuSans.ttf',size*S)
def shorten(s,f,width):
    s=' '.join(s.split())[:180]
    if f.getlength(s)<=width*S:return s
    lo,hi=0,len(s)
    while lo<hi:
        m=(lo+hi+1)//2
        if f.getlength(s[:m]+'…')<=width*S:lo=m
        else:hi=m-1
    return s[:lo].rstrip()+'…'
@lru_cache(maxsize=48)
def strip(text,size,weight,shade):
    f=font(size,weight)
    text=shorten(text,f,946)
    width=min(950,int(f.getlength(text)/S)+4) if text else 0
    im=Image.new("RGBA",(max(width,1)*S,24*S))
    if text:
        ImageDraw.Draw(im).text((2*S,11*S),text,font=f,anchor="lm",fill=(shade,shade,shade,255))
    return im.resize((max(1,width),24),Image.Resampling.LANCZOS),width

def atlas(title,artist,art,line):
    title=shorten(title,font(14,'Bold'),224 if art else 282)
    artist=shorten(artist,font(12),132 if art else 190)
    im=Image.new("RGBA",(W,H))
    widths=[]
    extra=''
    timings=word_table(line)
    if getattr(line,'words',None):
        rows=wrap_words(line.words)
        line=' '.join(t[2] for t in rows[0])
        if len(rows)>1:extra=' '.join(t[2] for t in rows[1])
    elif font(13).getlength(line)>280*S:
        length=len(shorten(line,font(13),280))
        cut=line.rfind(' ',0,length)
        if cut<length//2:cut=max(1,length-1)
        line,extra=line[:cut],shorten(line[cut:].strip(),font(13),280)
    for i,params in enumerate(((title,14,"Bold",252),(artist,12,"Medium",188),(line,13,"Medium",255),(extra,13,"Medium",255))):
        row,width=strip(*params)
        im.paste(row,(0,24*i))
        widths.append(width)
    if art:
        cover_gray=ImageOps.grayscale(art).convert("RGBA")
        mask=Image.new("L",cover_gray.size)
        ImageDraw.Draw(mask).rounded_rectangle((0,0,103,103),radius=15,fill=255)
        cover_gray.putalpha(mask)
        im.paste(cover_gray.resize((52,52),Image.Resampling.LANCZOS),(324,8))
    return im.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes(),widths,timings

def choose(players,last):
    active=[p for p in players if p.props.playback_status!=P.PlaybackStatus.STOPPED]
    playing=[p for p in active if p.props.playback_status==P.PlaybackStatus.PLAYING]
    candidates=playing or active
    return last if last in candidates else next(iter(candidates),None)

def command(player,cmd):
    if not player: return
    if cmd==b'1': player.previous()
    elif cmd==b'2': player.play_pause()
    elif cmd==b'3': player.next()

def publish(mem,state,ms=0,total=0,elapsed=0,span=0,texture=None,track_id=0):
    seq,_,_,rev=struct.unpack_from("<4I",mem,0)
    seq&=~1
    struct.pack_into("<I",mem,0,seq+1)
    if texture:
        pixels,widths,words=texture
        mem[64:TABLE]=pixels
        struct.pack_into('<I',mem,48,len(words))
        for i,word in enumerate(words):struct.pack_into('<4I',mem,TABLE+i*16,*word)
        struct.pack_into("<3I",mem,24,*widths[:3])
        struct.pack_into("<I",mem,52,widths[3])
        rev+=1
    struct.pack_into("<I",mem,4,state)
    struct.pack_into("<3I",mem,12,rev,min(ms,360000000),min(total,360000000))
    struct.pack_into("<3I",mem,36,min(elapsed,360000000),min(span,360000000),track_id)
    struct.pack_into("<I",mem,0,seq+2)

def main(pid):
    os.umask(0o077)
    manager=P.PlayerManager.new()
    def add(manager,name):
        try: manager.manage_player(P.Player.new_from_name(name))
        except GLib.Error: pass
    manager.connect("name-appeared",add)
    for name in manager.props.player_names or []: add(manager,name)
    loop=GLib.MainLoop()
    previous=player=track=art_job=lrc_job=None
    pool=ThreadPoolExecutor(2)
    enabled,online=True,True
    config_stamp=None
    config_at=0
    track_id=0
    visual=None
    retry_at=0
    retries=0
    def tick():
        nonlocal previous,player,track,art_job,lrc_job,enabled,online,config_at,config_stamp,track_id,visual,retry_at,retries
        try: os.kill(pid,0)
        except ProcessLookupError:
            loop.quit()
            return False
        try:
            now=time.monotonic()
            if now>=config_at:
                config_at=now+3
                ini=Path("speedrun.ini")
                modified=ini.stat().st_mtime_ns if ini.exists() else None
                if modified!=config_stamp:
                    cfg=configparser.ConfigParser(interpolation=None,strict=False)
                    cfg.read(ini,encoding='utf-8-sig')
                    enabled=cfg.getboolean('hud','media',fallback=True)
                    online=cfg.getboolean('hud','online_lyrics',fallback=True)
                    config_stamp=modified
            struct.pack_into('<I',mem,8,int(now)&0xffffffff)
            player=choose(manager.props.players or [],player) if enabled else None
            if CMD.exists():
                with CMD.open('rb') as f: cmd=f.read(1)
                CMD.unlink(missing_ok=True)
                command(player,cmd)
            if not player:
                if previous is not None:publish(mem,0)
                previous=track=visual=None
                return True
            meta=player.props.metadata
            if hasattr(meta,'unpack'):meta=meta.unpack()
            meta=meta or {}
            title=player.get_title() or ''
            artist=player.get_artist() or ''
            length=max(0,int(meta.get('mpris:length') or 0)//1000000)
            url=meta.get('mpris:artUrl','')
            uri=meta.get('xesam:url','')
            embedded=str(meta.get('xesam:asText') or '')[:500000]
            album=meta.get('xesam:album') or ''
            key=(title,artist,uri,length,online,album,embedded)
            params=(title,artist,album,length,uri,embedded,online)
            if key!=track:
                track_id+=1
                for job in (art_job,lrc_job):
                    if job:job.cancel()
                art_job=pool.submit(cover,url,uri,title)
                lrc_job=pool.submit(lyrics,*params)
                retry_at=now+35
                retries=0
                tick.art_url=url
                track=key
            elif url!=tick.art_url:
                art_job.cancel()
                art_job=pool.submit(cover,url,uri,title)
                tick.art_url=url
                visual=previous=None
            try:ms=max(0,player.get_position()//1000)
            except GLib.Error:ms=0
            art=art_job.result() if art_job.done() else None
            lines=lrc_job.result() if lrc_job.done() else []
            if online and not lines and lrc_job.done() and now>=retry_at and retries<1:
                retries+=1
                lrc_job=pool.submit(lyrics,*params)
            i=bisect.bisect_right(lines,ms,key=lambda v:v[0])-1
            if not lrc_job.done():line='Поиск текста…'
            elif not lines:line='Текст не найден' if online else 'Поиск текста выключен'
            elif i<0:line='♪'
            else:line=lines[i][1] or '♪' 
            start=lines[i][0] if i>=0 else ms
            end=lines[i+1][0] if i+1<len(lines) else length*1000
            playing=player.props.playback_status==P.PlaybackStatus.PLAYING
            view=(track_id,art is not None,line,i)
            state=(view,ms,playing)
            if previous!=state:
                texture=atlas(title or player.props.player_name,artist or player.props.player_name,art,line) if visual!=view else None
                publish(mem,(1 if playing else 2) | (4 if art else 0),ms,length*1000,max(0,ms-start),max(0,end-start),texture,track_id)
                visual=view
                previous=state
        except Exception as e:
            if not getattr(tick,'warned',False):print('media:',type(e).__name__,file=sys.stderr);tick.warned=True
        return True
    STATE.unlink(missing_ok=True)
    CMD.unlink(missing_ok=True)
    with STATE.open('x+b') as out:
        out.truncate(SIZE)
        with mmap.mmap(out.fileno(),SIZE) as mem:
            try:
                GLib.timeout_add(90,tick)
                loop.run()
            finally:
                publish(mem,0)
                STATE.unlink(missing_ok=True)
                CMD.unlink(missing_ok=True)
                pool.shutdown(wait=False,cancel_futures=True)
if __name__=="__main__":main(int(sys.argv[1]))

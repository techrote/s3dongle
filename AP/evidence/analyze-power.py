import csv, json, statistics, sys
from datetime import datetime, timezone, timedelta
from pathlib import Path

rows=list(csv.DictReader(Path(sys.argv[1] if len(sys.argv)>1 else 'AP/evidence/temperature-readings-power-trial.csv').open()))
for r in rows:
    for k,v in list(r.items()):
        if k!='timestamp_utc':
            try:r[k]=float(v)
            except ValueError:pass
    # All samples are 24 October 2026, before the UK DST transition on the 25th.
    r['local']=datetime.fromisoformat(r['timestamp_utc']).astimezone(timezone(timedelta(hours=1))).strftime('%H:%M:%S')
for a,b in zip(rows, rows[1:]):
    dt=(b['ms']-a['ms'])/1000
    for k in ['up','down']:
        b[k+'_mbps']=((b[k+'_bytes']-a[k+'_bytes'])%2**32)*8/dt/1e6 if dt>0 else 0
segments=[]
for r in rows:
    if not segments or segments[-1][0]['cpu_mhz']!=r['cpu_mhz']:segments.append([])
    segments[-1].append(r)
for s in segments:
    first,last=s[0],s[-1]
    stats={'clock':first['cpu_mhz'],'start':first['local'],'end':last['local'],'seconds':(last['ms']-first['ms'])/1000,'temp_start':first['temp_c'],'temp_end':last['temp_c'],'peak':max(r['temp_c'] for r in s),'peak_at':max(s,key=lambda r:r['temp_c'])['local']}
    for key in ['up','down']:
        active=[r[key+'_mbps'] for r in s if r.get(key+'_mbps',0)>1]
        stats[key]={'MB':(last[key+'_bytes']-first[key+'_bytes'])/1e6,'active_s':len(active),'median':statistics.median(active) if active else None,'max':max(active) if active else None}
    for key in ['wifi_rx','usb_tx','usb_rx','wifi_tx','drop_up','drop_down','drop_usb','wifi_err']:
        stats[key]=last[key]-first[key]
    for key in ['pending_ms','q_up','q_down']:stats['max_'+key]=max(r[key] for r in s)
    stats['heap_min']=min(r['heap'] for r in s)
    stats['not_ready']=sum(r['ready']!=1 for r in s)
    print(json.dumps(stats))
print('30 SECOND BUCKETS: local,clock,temp(min/median/max),up/down Mbps mean, drops/errors delta')
for start in range(0,len(rows),30):
    s=rows[start:start+30]; a,b=s[0],s[-1]
    if max(r.get('up_mbps',0)+r.get('down_mbps',0) for r in s)<0.4 and max(r['temp_c'] for r in s)<65:continue
    print(a['local'],int(a['cpu_mhz']),[min(r['temp_c'] for r in s),round(statistics.median(r['temp_c'] for r in s),1),max(r['temp_c'] for r in s)],*[round(statistics.mean(r.get(k+'_mbps',0) for r in s),3) for k in ['up','down']],*[int(b[k]-a[k]) for k in ['drop_up','wifi_err']])

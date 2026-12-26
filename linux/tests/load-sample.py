"""Read-only, whole-device counters. Does not attach to any program."""
import csv, pathlib, os, sys, time, statistics
base=pathlib.Path('/sys/class/drm/card0/device')
hwmon=next((base/'hwmon').glob('hwmon*'))
log=pathlib.Path(os.environ['F'])/'Logs/Launch.log'
prefix=pathlib.Path(os.environ['P']).stat()
sock=pathlib.Path(f"/tmp/.wine-{os.getuid()}/server-{prefix.st_dev:x}-{prefix.st_ino:x}/socket")
def cpu():
    table=[]
    for row in pathlib.Path('/proc/stat').read_text().splitlines():
        if row.startswith('cpu') and row[3].isdigit():
            values=[int(v) for v in row.split()[1:9]]
            table.append((sum(values),values[3]+values[4]))
    return table
def read(file):
    return int(file.read_text())
def sample():
    then=cpu()
    for _ in range(90):
        time.sleep(0.5)
        cur=cpu()
        pct=[round(100-(b-y)*100/max(a-x,1),2) for (a,b),(x,y) in zip(cur,then)]
        yield (time.time(),int(sock.is_socket()),log.stat().st_size, read(base/'gpu_busy_percent'),read(base/'mem_busy_percent'),read(base/'mem_info_vram_used')//1048576,read(hwmon/'temp1_input')/1000, read(hwmon/'power1_average')/1e6,max(pct),sum(pct)/len(pct),*pct)
        then=cur
rows=[]
names=['time','wine','log_bytes','gpu_busy','mem_busy','vram_mib','gpu_deg','gpu_watts','cpu_max_pct','cpu_mean_pct']+[f'cpu{i}' for i in range(len(cpu()))]
with open(sys.argv[1],'w') as f:
    w=csv.writer(f);w.writerow(names)
    for row in sample():
        rows.append(row); w.writerow(row);f.flush()
print('Whole-device samples',len(rows),'Wine active',sum(x[1] for x in rows),'log bytes added',rows[-1][2]-rows[0][2])
for label,values in zip(names[3:10],list(zip(*rows))[3:10]): print(label, 'median', round(statistics.median(values),2),'p95',round(sorted(values)[int(.95*len(values))],2))

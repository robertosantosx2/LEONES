#!/usr/bin/env python3
"""Build and run paired AVX2/AVX-VNNI Q8_0 kernel microbenchmarks."""
import argparse, csv, hashlib, json, os, pathlib, platform, random, subprocess, sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
BENCH = ROOT / "research/benchmarks/q8-avx2-vnni-microbenchmark-20261203/bench_q8.c"

def run(cmd):
    subprocess.run(cmd, cwd=ROOT, check=True)

def build(outdir):
    outdir.mkdir(parents=True, exist_ok=True)
    bins = {}
    for variant, enabled in (("avx2", "0"), ("avx_vnni", "1")):
        obj = outdir / f"matmul-{variant}.o"
        exe = outdir / f"bench-{variant}"
        run(["nasm", "-f", "elf64", "-DFAST_Q8=1", "-DAVX1=0",
             f"-DAVX_VNNI={enabled}", "-Ishared/", "shared/matmul.asm", "-o", str(obj)])
        run([os.environ.get("CC", "cc"), "-O2", "-Wall", "-Wextra",
             f"-DBENCH_VNNI={enabled}", "-no-pie", "-Wl,--gc-sections",
             str(BENCH), str(obj), "-lm", "-o", str(exe)])
        bins[variant] = exe
    return bins

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--out", default="artifacts/q8-kernel-microbench")
    ap.add_argument("--ks", default="256,288,320,352")
    ap.add_argument("--rows", type=int, default=8)
    ap.add_argument("--warmups", type=int, default=5)
    ap.add_argument("--samples", type=int, default=15)
    ap.add_argument("--iterations", type=int, default=2000)
    ap.add_argument("--seed", type=int, default=20261203)
    ap.add_argument("--cpus", help="comma-separated CPU IDs; pins each child to this set")
    ap.add_argument("--build-only", action="store_true", help="compile both variants without running the benchmark")
    a=ap.parse_args()
    ks=[int(x) for x in a.ks.split(",")]
    if any(k<256 or k>16384 or k%32 for k in ks): ap.error("K must be 256..16384 and divisible by 32")
    if a.rows<1 or a.rows>512 or a.samples<1 or a.iterations<1: ap.error("invalid rows/samples/iterations")
    out=pathlib.Path(a.out); out.mkdir(parents=True,exist_ok=True)
    bins=build(out/"bin")
    if a.build_only:
        print("Built AVX2 and AVX-VNNI benchmark binaries in " + str(out / "bin"))
        return
    affinity=None
    if a.cpus:
        affinity={int(x) for x in a.cpus.split(",")}
        if not affinity: ap.error("--cpus cannot be empty")
    rng=random.Random(a.seed)
    csv_path=out/"samples.csv"
    all_rows=[]
    with csv_path.open("w",newline="") as f:
        writer=None
        for k in ks:
            for sample in range(a.samples):
                order=["avx2","avx_vnni"]
                if rng.randrange(2): order.reverse()
                for variant in order:
                    cmd=[str(bins[variant]),str(k),str(a.rows),str(a.warmups),"1",str(a.iterations)]
                    preexec=(lambda cpus=affinity: os.sched_setaffinity(0,cpus)) if affinity else None
                    p=subprocess.run(cmd,cwd=ROOT,text=True,capture_output=True,check=True,preexec_fn=preexec)
                    lines=[line for line in p.stdout.splitlines() if line and not line.startswith("variant,")]
                    reader=csv.DictReader(["variant,K,rows,format,sample,iterations,elapsed_ns,ns_per_row,rows_per_s,checksum"]+lines)
                    for row in reader:
                        row["pair_sample"]=sample
                        if writer is None:
                            fields=list(row.keys()); writer=csv.DictWriter(f,fieldnames=fields); writer.writeheader()
                        writer.writerow(row); all_rows.append(row)
                    if p.stderr: print(p.stderr,file=sys.stderr,end="")
    paired={}
    for row in all_rows:
        paired[(row["K"],row["format"],str(row["pair_sample"]),row["variant"])]=float(row["checksum"])
    for k in ks:
        for fmt in ("q8_v1_fp32","q8_v2_fp16"):
            for sample in range(a.samples):
                x=paired[(str(k),fmt,str(sample),"avx2")]
                y=paired[(str(k),fmt,str(sample),"avx_vnni")]
                if abs(x-y)>1e-5:
                    raise SystemExit(f"checksum mismatch K={k} format={fmt} pair={sample}: {x} vs {y}")
    commit=subprocess.check_output(["git","rev-parse","HEAD"],cwd=ROOT,text=True).strip()
    def sha(path):
        h=hashlib.sha256()
        with path.open("rb") as stream:
            for chunk in iter(lambda:stream.read(1<<20),b""): h.update(chunk)
        return h.hexdigest()
    cpu_flags=""
    try:
        for line in pathlib.Path("/proc/cpuinfo").read_text().splitlines():
            if line.startswith("flags"):
                cpu_flags=line.split(":",1)[1].strip(); break
    except OSError: pass
    metadata={"commit":commit,"platform":platform.platform(),"machine":platform.machine(),
              "cpu_flags":cpu_flags,"binary_sha256":{k:sha(v) for k,v in bins.items()},
              "K":ks,"rows":a.rows,"warmups":a.warmups,"paired_samples":a.samples,
              "iterations":a.iterations,"seed":a.seed,"cpus":sorted(affinity) if affinity else "inherited",
              "timer":"CLOCK_MONOTONIC_RAW","checksum_tolerance":1e-5}
    meta_path=out/"metadata.json"
    meta_path.write_text(json.dumps(metadata,indent=2)+"\n")
    print(f"CSV: {csv_path}")
    print(f"Metadata: {meta_path}")
    print(f"Commit: {commit}")
    print(f"Paired checksum verification: PASS ({len(ks)*2*a.samples} cells)")
if __name__=="__main__": main()

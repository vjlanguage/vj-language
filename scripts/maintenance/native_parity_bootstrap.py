#!/usr/bin/env python3
"""Restore the frozen verifier into an empty isolated canonical prefix before execution."""
from pathlib import Path
import argparse,json,platform,sys,zipfile
import native_parity_continue as continuation

m=continuation.m


def main(archive,scratch,receipt):
    m.require(sys.platform=='linux'and platform.machine()=='x86_64','native Linux x86 bootstrap required')
    m.require(m.PYTHON.resolve(strict=True)==m.PYTHON and m.PYTHON.is_dir()and not any(m.PYTHON.iterdir()),'bootstrap verifier prefix must be canonical and empty')
    m.require(archive.stat().st_size==continuation.PARTIAL_ARCHIVE_BYTES and m.sha(archive)==continuation.PARTIAL_ARCHIVE_SHA,'bootstrap partial ZIP differs')
    names=['python-runtime.tar.gz','python-runtime.tar.gz.json']
    with zipfile.ZipFile(archive)as package:
        index=package.getinfo('dependency-package-inputs.json');m.require(index.file_size<=1048576,'dependency identity index exceeds budget')
        frozen=json.loads(package.read(index));members=[package.getinfo('dependencies/'+name)for name in names]
        m.require(sum(row.file_size for row in members)<=134217728,'bootstrap scratch budget exceeded')
        scratch.mkdir(parents=True,exist_ok=False)
        for name,row in zip(names,members):
            with package.open(row)as source,(scratch/name).open('xb')as target:
                for block in iter(lambda:source.read(1048576),b''):target.write(block)
            m.require(m.sha(scratch/name)==frozen[str(continuation.PARTIAL/'dependencies'/name)],'bootstrap dependency bytes differ')
    dep=m.load('bootstrap_dependency_archive',m.CONTROL/'lib/maintenance/dependency_archive.py')
    manifest=json.loads((scratch/names[1]).read_text())
    dep.restore(scratch/names[0],manifest,allowed_roots=[m.PYTHON,m.MODULES,m.NODE_ROOT],max_expanded=536870912)
    m.require(m.sha(m.PYTHON/'bin/python3.11')=='9e23d00f8ab84fc52db8753635799aaa5fc94b8260601d65cc6100d2ec896cea','restored verifier interpreter differs')
    m.write(receipt,{'status':'frozen-verifier-restored-to-empty-isolated-prefix','bootstrapInterpreter':sys.executable,'bootstrapSourceSha256':m.sha(Path(__file__).resolve()),'partialZipSha256':continuation.PARTIAL_ARCHIVE_SHA,'dependencyArchiveSha256':manifest['archiveSha256'],'expandedBytes':manifest['expandedBytes'],'files':len(manifest['files']),'overwrittenFiles':0,'installersRun':False})


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--partial-archive',type=Path,required=True);parser.add_argument('--scratch',type=Path,required=True);parser.add_argument('--receipt',type=Path,required=True);args=parser.parse_args();main(args.partial_archive,args.scratch,args.receipt)

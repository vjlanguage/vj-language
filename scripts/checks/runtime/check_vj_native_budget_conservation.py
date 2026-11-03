#!/usr/bin/env python3
"""Verify native aggregate conservation on an authenticated functional profile."""
from pathlib import Path
import argparse,json

def verify(path: Path) -> dict:
    value=json.loads(path.read_text())
    execution=value['execution']
    leaves=execution['nativeScalarLeafCompletions']
    total=execution['nativeInstructions']
    rows=value['functions']
    if type(leaves)is not int or leaves<=0:
        raise ValueError('functional fixture did not exercise the scalar leaf path')
    if type(total)is not int or total<leaves:
        raise ValueError('native aggregate must cover the exercised leaf charges')
    rooted=0
    for row in rows:
        counts=row['rootedTierInstructions']
        if len(counts)!=3 or any(type(n)is not int or n<0 for n in counts):
            raise ValueError('rooted tier budget population is invalid')
        rooted+=sum(counts)
    if total!=rooted:
        raise ValueError(f'native aggregate double counts work: global={total}, rooted={rooted}, excess={total-rooted}, leaves={leaves}')
    return {'status':'passed-native-budget-conservation','nativeChargedBudget':total,'scalarLeafCompletions':leaves,'performance':'unknown'}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('profile',type=Path)
    print(json.dumps(verify(parser.parse_args().profile)))

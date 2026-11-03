"""Data-only ten-pair statistics; no application execution or performance acquisition.

Preserve the reviewed Express estimator and deterministic pointwise bootstrap.
CPU intervals propagate a conservative two-tick error per runtime delta.
"""
import math
import random
import statistics

BOOTSTRAPS = 10000
SEED = 20261026


def number(value):
    return type(value) in (int, float) and math.isfinite(value)


def quantile(values, probability):
    values = sorted(values); rank = (len(values) - 1) * probability
    low = math.floor(rank); high = math.ceil(rank)
    return values[low] + (values[high] - values[low]) * (rank - low)


def summarize(values):
    if len(values) != 10 or not all(number(v) and v >= 0 for v in values):
        return {'status': 'unknown', 'rounds': values}
    generator = random.Random(SEED)
    medians = [statistics.median(generator.choices(values, k=10)) for _ in range(BOOTSTRAPS)]
    return {'status': 'measured', 'n': 10, 'rounds': values, 'mean': statistics.mean(values),
            'median': statistics.median(values), 'sampleStandardDeviation': statistics.stdev(values),
            'min': min(values), 'max': max(values), 'medianConfidence95': [quantile(medians, .025), quantile(medians, .975)]}


def paired(candidate, node, throughput=False):
    if len(candidate) != 10 or len(node) != 10 or not all(number(a) and a >= 0 and number(b) and b > 0 for a, b in zip(candidate, node)):
        return {'status': 'unknown', 'decision': 'unknown'}
    result = summarize([a / b for a, b in zip(candidate, node)])
    low, high = result['medianConfidence95']
    result['decision'] = ('pass' if low >= .5 else 'fail' if high < .5 else 'inconclusive') if throughput else ('pass' if high <= 2 else 'fail' if low > 2 else 'inconclusive')
    return result


def paired_cpu(candidate, node, clock_ticks, requests=8192):
    result = paired(candidate, node)
    result['decision'] = 'unknown'
    if not number(clock_ticks) or clock_ticks <= 0 or type(requests) is not int or requests <= 0:
        return result
    # Each endpoint sums two independently quantized CPU counters. The delta
    # has a conservative two-tick absolute error envelope per runtime.
    error = 2000 / clock_ticks / requests
    result['quantizationErrorMsPerValidatedResponse'] = error
    if result['status'] != 'measured':
        return result
    result['measurementEnvelope'] = {'vj': [[max(0, v-error), v+error] for v in candidate],
                                     'node': [[max(0, v-error), v+error] for v in node]}
    if any(value <= error for value in node):
        result['decisionReason'] = 'CPU denominator envelope includes zero'
        result['decisionConfidence95IncludingQuantization'] = None
        return result
    low = [max(0, a-error)/(b+error) for a, b in zip(candidate, node)]
    high = [(a+error)/(b-error) for a, b in zip(candidate, node)]
    generator = random.Random(SEED); lower = []; upper = []
    for _ in range(BOOTSTRAPS):
        indices = generator.choices(range(10), k=10)
        lower.append(statistics.median(low[index] for index in indices))
        upper.append(statistics.median(high[index] for index in indices))
    interval = [quantile(lower, .025), quantile(upper, .975)]
    result['decisionConfidence95IncludingQuantization'] = interval
    result['decision'] = 'pass' if interval[1] <= 2 else 'fail' if interval[0] > 2 else 'inconclusive'
    return result

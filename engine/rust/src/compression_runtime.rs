use std::io::Read;

pub(crate) fn inflate(input: &[u8], encoding: &str, limit: i64) -> (i64, Vec<u8>) {
    let Ok(limit) = u64::try_from(limit) else {
        return (413, Vec::new());
    };
    let result = match encoding {
        "identity" => {
            if input.len() as u64 > limit {
                return (413, Vec::new());
            }
            return (0, input.to_vec());
        }
        "gzip" => gzip(input, limit),
        "deflate" => bounded(flate2::bufread::ZlibDecoder::new(input), limit),
        "br" => bounded(brotli::Decompressor::new(input, 4096), limit),
        "zstd" => zstd::stream::read::Decoder::new(input)
            .map_err(|_| 400)
            .and_then(|reader| bounded(reader, limit)),
        _ => return (415, Vec::new()),
    };
    match result {
        Ok(bytes) => (0, bytes),
        Err(status) => (status, Vec::new()),
    }
}

fn bounded(reader: impl Read, limit: u64) -> Result<Vec<u8>, i64> {
    let mut output = Vec::new();
    append_bounded(reader, &mut output, limit)?;
    Ok(output)
}

fn append_bounded(reader: impl Read, output: &mut Vec<u8>, limit: u64) -> Result<(), i64> {
    let remaining = limit - output.len() as u64;
    let count = reader.take(remaining + 1).read_to_end(output).map_err(|_| 400)?;
    if count as u64 > remaining {
        return Err(413);
    }
    Ok(())
}

fn gzip(mut input: &[u8], limit: u64) -> Result<Vec<u8>, i64> {
    let mut output = Vec::new();
    loop {
        let mut member = flate2::bufread::GzDecoder::new(input);
        append_bounded(&mut member, &mut output, limit)?;
        input = member.into_inner();
        if input.is_empty() || input[0] == 0 {
            return Ok(output);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Write;

    #[test]
    fn inflates_each_format_and_enforces_decoded_limit() {
        let payload = b"compressed request body";
        let mut gzip = flate2::write::GzEncoder::new(Vec::new(), flate2::Compression::fast());
        gzip.write_all(payload).unwrap();
        let gzip = gzip.finish().unwrap();
        let mut deflate = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::fast());
        deflate.write_all(payload).unwrap();
        let deflate = deflate.finish().unwrap();
        let mut brotli = Vec::new();
        brotli::CompressorWriter::new(&mut brotli, 4096, 4, 20)
            .write_all(payload)
            .unwrap();
        let zstd = zstd::stream::encode_all(&payload[..], 1).unwrap();
        let length = payload.len() as i64;
        for (encoding, bytes) in [
            ("gzip", gzip.as_slice()),
            ("deflate", deflate.as_slice()),
            ("br", brotli.as_slice()),
            ("zstd", zstd.as_slice()),
            ("identity", &payload[..]),
        ] {
            assert_eq!(inflate(bytes, encoding, length), (0, payload.to_vec()), "{encoding}");
            assert_eq!(inflate(bytes, encoding, length - 1), (413, Vec::new()), "{encoding}");
            if encoding != "identity" {
                assert_eq!(inflate(&bytes[..bytes.len() - 1], encoding, length), (400, Vec::new()), "{encoding}");
            }
        }
        let mut members = [gzip.as_slice(), gzip.as_slice()].concat();
        members.extend_from_slice(&[0, 0]);
        assert_eq!(inflate(&members, "gzip", length * 2), (0, payload.repeat(2)));
        assert_eq!(inflate(payload, "unknown", length), (415, Vec::new()));
    }
}

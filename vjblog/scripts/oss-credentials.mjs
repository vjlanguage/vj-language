const sessionSeconds = 900;
const refreshLeadMilliseconds = 60_000;
const stsTimeoutMilliseconds = 2_500;

export async function createOSSClient(configuration, { readObjectAcl = false } = {}) {
  const { default: OSS } = await import("ali-oss");
  const { clientOptions, roleArn, prefix, stsEndpoint } = configuration;
  if (!roleArn) return new OSS(clientOptions);

  const { accessKeyId, accessKeySecret, bucket, stsToken } = clientOptions;
  if (stsToken) {
    throw new Error("OSS role assumption requires a RAM user access key pair.");
  }
  const sts = new OSS.STS({
    accessKeyId,
    accessKeySecret,
    endpoint: stsEndpoint,
  });
  const policy = {
    Version: "1",
    Statement: [{
      Effect: "Allow",
      Action: ["oss:PutObject", "oss:GetObject", "oss:DeleteObject", ...(readObjectAcl ? ["oss:GetObjectAcl"] : [])],
      Resource: [`acs:oss:*:*:${bucket}/${prefix}/*`],
    }],
  };

  let session;
  let pending;
  async function assumeRole() {
    let credentials;
    try {
      ({ credentials } = await sts.assumeRole(roleArn, policy, sessionSeconds, "vjblog-media", {
        timeout: stsTimeoutMilliseconds,
      }));
    } catch {
      throw new Error("Could not assume the OSS storage role.");
    }

    const expiresAt = Date.parse(credentials?.Expiration);
    if (!credentials?.AccessKeyId || !credentials.AccessKeySecret || !credentials.SecurityToken ||
        !Number.isFinite(expiresAt) || expiresAt <= Date.now()) {
      throw new Error("The OSS storage role did not return a usable session.");
    }
    session = {
      expiresAt,
      credentials: {
        accessKeyId: credentials.AccessKeyId,
        accessKeySecret: credentials.AccessKeySecret,
        stsToken: credentials.SecurityToken,
      },
    };
    return session.credentials;
  }

  async function getCredentials() {
    if (session && Date.now() < session.expiresAt - refreshLeadMilliseconds) {
      return session.credentials;
    }
    pending ??= assumeRole().finally(() => { pending = undefined; });
    return pending;
  }

  return new OSS({
    ...clientOptions,
    ...await getCredentials(),
    refreshSTSToken: getCredentials,
    // SDK requests consult the credential provider. It owns expiry and shares
    // one in-flight AssumeRole call across concurrent refreshes.
    refreshSTSTokenInterval: 0,
  });
}

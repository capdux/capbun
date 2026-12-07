import * as b from "bindgenv2";

export const SSLConfigSingleFile = b.union("SSLConfigSingleFile", {
  string: b.String,
  buffer: b.ArrayBuffer,
  file: b.Blob,
});

export const SSLConfigFile = b.union("SSLConfigFile", {
  none: b.null,
  string: b.String,
  buffer: b.ArrayBuffer,
  file: b.Blob,
  array: b.Array(SSLConfigSingleFile),
});

export const ALPNProtocols = b.union("ALPNProtocols", {
  none: b.null,
  string: b.String,
  buffer: b.ArrayBuffer,
});

export const TLSVersion = b.union("TLSVersion", {
  none: b.null,
  string: b.String,
  number: b.u16,
});

export const SSLConfig = b.dictionary(
  {
    name: "SSLConfig",
    userFacingName: "TLSOptions",
    generateConversionFunction: true,
  },
  {
    passphrase: b.String.nullable,
    dhParamsFile: {
      type: b.String.nullable,
      internalName: "dh_params_file",
    },
    serverName: {
      type: b.String.nullable,
      internalName: "server_name",
      altNames: ["servername"],
    },
    lowMemoryMode: {
      type: b.bool,
      default: false,
      internalName: "low_memory_mode",
    },
    rejectUnauthorized: {
      type: b.bool.nullable,
      internalName: "reject_unauthorized",
    },
    requestCert: {
      type: b.bool,
      default: false,
      internalName: "request_cert",
    },
    allowPartialTrustChain: {
      type: b.bool,
      default: false,
      internalName: "allow_partial_trust_chain",
    },
    ca: SSLConfigFile,
    cert: SSLConfigFile,
    key: SSLConfigFile,
    crl: SSLConfigFile,
    sigalgs: b.String.nullable,
    ecdhCurve: {
      type: b.String.nullable,
      internalName: "ecdh_curve",
    },
    sessionTimeout: {
      type: b.u32.nullable,
      internalName: "session_timeout",
    },
    secureOptions: {
      type: b.u32,
      default: 0,
      internalName: "secure_options",
    },
    minVersion: {
      type: TLSVersion,
      internalName: "min_version",
    },
    maxVersion: {
      type: TLSVersion,
      internalName: "max_version",
    },
    keyFile: {
      type: b.String.nullable,
      internalName: "key_file",
    },
    certFile: {
      type: b.String.nullable,
      internalName: "cert_file",
    },
    caFile: {
      type: b.String.nullable,
      internalName: "ca_file",
    },
    ALPNProtocols: {
      type: ALPNProtocols,
      internalName: "alpn_protocols",
    },
    ciphers: b.String.nullable,
    clientRenegotiationLimit: {
      type: b.u32,
      default: 0,
      internalName: "client_renegotiation_limit",
    },
    clientRenegotiationWindow: {
      type: b.u32,
      default: 0,
      internalName: "client_renegotiation_window",
    },
  },
);

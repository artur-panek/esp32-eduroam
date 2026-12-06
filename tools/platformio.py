"""Install the EAP certificate-date link hook in the final firmware."""

from SCons.Script import DefaultEnvironment

Import("env")

DefaultEnvironment().AppendUnique(
    LINKFLAGS=["-Wl,--wrap=mbedtls_x509_crt_verify_restartable"]
)

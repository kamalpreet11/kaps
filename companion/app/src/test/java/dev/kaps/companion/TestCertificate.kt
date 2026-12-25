package dev.kaps.companion

/** Self-signed, for "test-client", made for these tests alone. It opens nothing. */
object TestCertificate {
    private const val CERTIFICATE = "MIIBYDCCAQagAwIBAgIUJwM5NKDDyZtq3dG+kyl/kN75WcQwCgYIKoZIzj0EAwIwFjEUMBIGA1UEAwwLdGVzdC1jbGllbnQwHhcNMjYxMjI1MjMzMDI2WhcNMzYxMjIyMjMzMDI2WjAWMRQwEgYDVQQDDAt0ZXN0LWNsaWVudDBZMBMGByqGSM49AgEGCCqGSM49AwEHA0IABCr0zeyVMybYLLyKK6cjhUwfQ0VoKa8nAIcYgQJygs62IExPB/1RHWu6EmebSsgWgDM0W8PCVOhKeFShd/pVkvWjMjAwMB0GA1UdDgQWBBTrpHoYWihti9gYyYzeS9x2a17jzTAPBgNVHRMBAf8EBTADAQH/MAoGCCqGSM49BAMCA0gAMEUCIQDoW4ZAaE4trAYdJekl/H7DkkIg+j5h2hwiJpqyo3xisAIgC+mFBLFOo0UypKJ66jE5PjIBfHOWP4dwtaM7PbtB2zY="
    private const val KEY = "MIGHAgEAMBMGByqGSM49AgEGCCqGSM49AwEHBG0wawIBAQQg4znvaN56LANXNvbhcZvDWctUYYQelxvOkTNBd/xzp4ahRANCAAQq9M3slTMm2Cy8iiunI4VMH0NFaCmvJwCHGIECcoLOtiBMTwf9UR1ruhJnm0rIFoAzNFvDwlToSnhUoXf6VZL1"
    private fun block(type: String, body: String) = "-----BEGIN $type-----\n${body.chunked(64).joinToString("\n")}\n-----END $type-----\n"
    val pem = block("CERTIFICATE", CERTIFICATE) + block("PRIVATE KEY", KEY)
}

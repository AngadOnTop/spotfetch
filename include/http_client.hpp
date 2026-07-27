#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Thrown when the request never reached the server (DNS failure,
// no route to host, timeout). Distinct from a non-2xx response,
// which is reported through HttpResponse::status_code.
class HttpTransportError : public std::runtime_error {
public:
    explicit HttpTransportError(
        const std::string& message
    );
};

struct HttpResponse {
    long status_code = 0;
    std::string body;
    std::vector<std::string> headers;
};

// Percent-encodes a single query-string component.
std::string url_encode_component(
    const std::string& value
);

// Case-insensitive lookup of a response header value.
std::optional<std::string> find_header(
    const HttpResponse& response,
    const std::string& name
);

HttpResponse http_get_response(
    const std::string& url,
    const std::vector<std::string>& headers = {}
);

HttpResponse http_put_response(
    const std::string& url,
    const std::vector<std::string>& headers = {},
    const std::string& body = ""
);

HttpResponse http_post_response(
    const std::string& url,
    const std::vector<std::string>& headers = {},
    const std::string& body = ""
);

std::string http_get(
    const std::string& url,
    const std::vector<std::string>& headers = {}
);

std::string http_post_form(
    const std::string& url,
    const std::vector<std::pair<std::string, std::string>>& form_fields,
    const std::vector<std::string>& headers = {}
);

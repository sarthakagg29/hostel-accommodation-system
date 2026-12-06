#pragma once
#include <map>
#include <string>

#include "HostelService.hpp"

// What every API handler returns: an HTTP status code and a JSON body.
struct ApiResult {
    int status;
    std::string body;
};

// Values sent by the client, e.g. {"rollNo": "S001"} becomes {"rollNo" -> "S001"}
using Fields = std::map<std::string, std::string>;

// These functions hold the API logic. They know nothing about the web
// library, so they can be tested directly.
ApiResult listRooms(HostelService& svc);
ApiResult listStudents(HostelService& svc);
ApiResult listAllotments(HostelService& svc);

ApiResult addStudent(HostelService& svc, const Fields& f);
ApiResult allot(HostelService& svc, const Fields& f);
ApiResult vacate(HostelService& svc, const Fields& f);

// used when the request body is not valid JSON
ApiResult badJson();

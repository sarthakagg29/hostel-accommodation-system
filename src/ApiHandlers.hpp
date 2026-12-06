#pragma once
#include <map>
#include <string>

#include "Auth.hpp"
#include "HostelService.hpp"

// What every API handler returns: an HTTP status code and a JSON body.
// setCookie is empty unless the handler wants the browser to store a cookie.
struct ApiResult {
    int status;
    std::string body;
    std::string setCookie;

    ApiResult(int s, std::string b, std::string cookie = "")
        : status(s), body(std::move(b)), setCookie(std::move(cookie)) {}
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

// rooms and batch actions. rollNos is one text with commas: "S001,S002,S003"
ApiResult addRoom(HostelService& svc, const Fields& f);
ApiResult allotBatch(HostelService& svc, const Fields& f);
ApiResult vacateBatch(HostelService& svc, const Fields& f);
ApiResult vacateRoom(HostelService& svc, const Fields& f);

// login and sessions
ApiResult login(AuthService& auth, const Fields& f);
ApiResult logout(AuthService& auth, const std::string& token);
ApiResult whoAmI(AuthService& auth, const std::string& token);

// 401, for protected requests without a valid login
ApiResult unauthorized();

// used when the request body is not valid JSON
ApiResult badJson();

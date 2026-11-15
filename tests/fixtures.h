#pragma once

// JSON the tests feed in, kept out of reel_tests.cpp because moc misreads
// raw string literals that contain brackets.

static const char fixture0[] = R"json({"MediaContainer":{"Directory":[
            {"key":"1","title":"Movies","type":"movie"},
            {"key":2,"title":"TV","type":"show"},
            {"key":"3","title":"Music","type":"artist"}]}})json";

static const char fixture1[] = R"json([
            {"name":"Phone","provides":"client","connections":[{"uri":"http://10.0.0.9:32500","local":true}]},
            {"name":"Den","provides":"server,player","accessToken":"abc","connections":[
                {"uri":"https://relay.plex.direct:8443","local":false,"relay":true},
                {"uri":"https://1-2-3-4.x.plex.direct:32400","local":false,"relay":false},
                {"uri":"http://192.168.1.20:32400","local":true,"relay":false}]}])json";

static const char fixture2[] = R"json({"MediaContainer":{"totalSize":40,"Metadata":[{
            "type":"episode","title":"Pilot","grandparentTitle":"Show","parentIndex":1,"index":2,
            "ratingKey":"55","Media":[{"Part":[{"key":"/library/parts/9/1/file.mkv"}]}]}]}})json";

static const char fixture3[] = R"json({"MediaContainer":{"size":0,"totalSize":40}})json";

static const char fixture4[] = R"json({"id":7,"code":"ABCD","authToken":null})json";

static const char fixture5[] = R"json({"id":7,"code":"ABCD","authToken":"user-token"})json";

static const char fixture6[] = R"json([{"name":"Den","provides":"server","accessToken":"server-token",
            "connections":[{"uri":"%1","local":true,"relay":false}]}])json";

static const char fixture7[] = R"json({"MediaContainer":{"Directory":[
            {"key":"1","title":"Movies","type":"movie"},{"key":"2","title":"TV","type":"show"}]}})json";

static const char fixture8[] = R"json({"MediaContainer":{"size":0,"totalSize":0}})json";

static const char fixture9[] = R"json({"MediaContainer":{"size":0,"totalSize":1}})json";

static const char fixture10[] = R"json({"MediaContainer":{"totalSize":1,"Metadata":[{"type":"episode","ratingKey":"55","title":"Pilot"}]}})json";

static const char fixture11[] = R"json({"MediaContainer":{"Metadata":[{"type":"episode",
            "ratingKey":"55","title":"Pilot","grandparentTitle":"Show","parentIndex":1,"index":1,
            "Media":[{"Part":[{"key":"/library/parts/9/file.mkv"}]}]}]}})json";

static const char fixture12[] = R"json({"Save": "Guardar", "Open": "Abrir"})json";

static const char fixture13[] = R"json({"Save": "Salvar"})json";

static const char fixture14[] = R"json({"%n clips": {"one": "%n clip", "other": "%n clips"}})json";

static const char fixture15[] = R"json({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})json";


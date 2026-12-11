#include "auth.h"
#include "controllers.h"
#include "tasks.h"
#include "tags.h"
#include "graph.h"
#include "importer.h"
#include "exporter.h"
#include <iostream>
using namespace std;
int main() {
    Router r;
    r.add("GET","/api/tasks",handleGetTasks); r.add("POST","/api/tasks",handlePostTasks);
    r.add("GET","/api/tasks/stats",handleGetTaskStats);r.add("GET","/api/graph",handleGraph);
    r.add("GET","/api/tags",handleTags);r.add("POST","/api/tags",handleTags);
    r.add("GET","/api/task-tags",handleTaskTags);r.add("POST","/api/task-tags",handleTaskTags);
    r.add("GET","/api/dependencies",handleDependencies);r.add("POST","/api/dependencies",handleDependencies);
    r.add("GET","/api/tasks/export",handleExportTasks);r.add("POST","/api/tasks/import",handleImportTasks);
    r.addPrefix("GET","/api/tasks/",handleGetTask);r.addPrefix("PATCH","/api/tasks/",handlePatchTaskStatus);r.addPrefix("DELETE","/api/tasks/",handleDeleteTask);
    int passed=0,total=0;
    auto check=[&](string name,bool ok){++total;if(ok)++passed;cout<<(ok?"[OK] ":"[FAIL] ")<<name<<'\n';};
    auto request=[&](string method,string path,string cookie="",string body="",string type="application/x-www-form-urlencoded",string origin=""){
        HttpRequest q;q.method=method;auto pos=path.find('?');q.path=path.substr(0,pos);if(pos!=string::npos)q.query=path.substr(pos+1);q.body=body;q.headers["content-type"]=type;q.headers["cookie"]=cookie;q.headers["host"]="localhost:8080";if(!origin.empty())q.headers["origin"]=origin;return dispatchAuthenticated(r,q);
    };
    auto cookie=[](HttpResponse response){string c=response.headers["Set-Cookie"];return c.substr(0,c.find(';'));};
    auto reg=[&](string u){return request("POST","/api/auth/register","","username="+u+"&password=LongPassword123!");};
    check("Anonymous API blocked",request("GET","/api/tasks").statusCode==401);
    check("Anonymous import blocked",request("POST","/api/tasks/import","","[]","application/json").statusCode==401);
    check("Bad username rejected",reg("ab").statusCode==400);
    check("Short password rejected",request("POST","/api/auth/register","","username=alice&password=123").statusCode==400);
    auto a=reg("Alice");string ca=cookie(a);check("Register",a.statusCode==201&&ca.size()==75&&a.body.find("LongPassword")==string::npos);
    check("Cookie attributes",a.headers["Set-Cookie"].find("HttpOnly; SameSite=Strict")!=string::npos);
    check("Case insensitive duplicate",reg("ALICE").statusCode==409);
    check("Me",request("GET","/api/auth/me",ca).body=="{\"id\":1,\"username\":\"alice\"}");
    check("Cross-origin write denied",request("POST","/api/tasks",ca,"name=Bad&priority=1","application/x-www-form-urlencoded","http://example.org").statusCode==403);
    check("Alice create",request("POST","/api/tasks",ca,"name=Private&priority=1").statusCode==201);
    check("Alice second task",request("POST","/api/tasks",ca,"name=Second&priority=2").statusCode==201);
    check("Alice tag",request("POST","/api/tags",ca,"name=A%3BB").statusCode==201);
    check("Alice assign tag",request("POST","/api/task-tags",ca,"taskId=1&tagId=1").statusCode==201);
    check("Alice dependency",request("POST","/api/dependencies",ca,"taskId=2&dependsOnId=1").statusCode==201);
    check("Alice blocked",request("PATCH","/api/tasks/2/status",ca,"status=true").statusCode==409);
    auto b=reg("bob");string cb=cookie(b);check("Bob register",b.statusCode==201);
    check("Bob empty tasks",request("GET","/api/tasks",cb).body=="[]");
    check("Bob cannot read Alice ID",request("GET","/api/tasks/1",cb).statusCode==404);
    check("Bob cannot delete Alice ID",request("DELETE","/api/tasks/1",cb).statusCode==404);
    check("Bob no tags",request("GET","/api/tags",cb).body=="[]");
    check("Bob no dependencies",request("GET","/api/dependencies",cb).body=="[]");
    check("Bob no graph nodes",request("GET","/api/graph",cb).body=="{\"nodes\":[],\"edges\":[],\"order\":[]}");
    check("Bob stats isolated",request("GET","/api/tasks/stats",cb).body.find("\"total\":0")!=string::npos);
    check("Bob invalid foreign tag",request("POST","/api/task-tags",cb,"taskId=1&tagId=1").statusCode==404);
    check("Bob owner id",request("POST","/api/tasks",cb,"name=BobTask&priority=2").body.find("\"ownerId\":2")!=string::npos);
    check("Alice not overwritten",request("GET","/api/tasks/1",ca).body.find("Private")!=string::npos);
    auto j=request("GET","/api/tasks/export?format=json",ca);auto c=request("GET","/api/tasks/export?format=csv",ca);
    check("JSON export includes relations",j.statusCode==200&&j.body.find("\"tags\":[\"A;B\"]")!=string::npos&&j.body.find("\"dependsOn\":[1]")!=string::npos);
    check("CSV export header",c.statusCode==200&&c.body.find("tagsJson,dependsOn")!=string::npos);
    check("Bob JSON roundtrip",request("POST","/api/tasks/import",cb,j.body,"application/json").statusCode==201);
    check("Imported owner is session user",request("GET","/api/tasks/2",cb).body.find("\"ownerId\":2")!=string::npos);
    check("Imported dependency remapped",request("GET","/api/dependencies",cb).body.find("\"dependsOnId\":2")!=string::npos);
    check("Bob CSV roundtrip",request("POST","/api/tasks/import",cb,c.body,"text/csv").statusCode==201);
    check("CSV semicolon tag intact",request("GET","/api/tags",cb).body=="[{\"id\":1,\"name\":\"A;B\"}]");
    check("Alice export remains isolated",request("GET","/api/tasks/export?format=json",ca).body==j.body);
    check("Unknown export format",request("GET","/api/tasks/export?format=xml",ca).statusCode==400);
    check("Logout",request("POST","/api/auth/logout",ca).statusCode==200);
    check("Old token rejected",request("GET","/api/tasks",ca).statusCode==401);
    check("Wrong password",request("POST","/api/auth/login","","username=alice&password=WrongPassword123!").statusCode==401);
    auto login=request("POST","/api/auth/login","","username=alice&password=LongPassword123!");ca=cookie(login);
    check("Login restores data",login.statusCode==200&&request("GET","/api/tasks/1",ca).body.find("Private")!=string::npos);
    auto second=request("POST","/api/auth/login","","username=alice&password=LongPassword123!");
    check("Rotation revokes previous token",request("GET","/api/tasks",ca).statusCode==401&&second.statusCode==200);ca=cookie(second);
    // Больше 1000 задач, цикл проверяется через разреженный DFS.
    string data="name,priority\n";for(int i=0;i<1200;++i)data+="Task"+to_string(i)+",3\n";
    check("Dynamic import >1000",request("POST","/api/tasks/import",ca,data,"text/csv").statusCode==201);
    check("Dynamic stats",request("GET","/api/tasks/stats",ca).body.find("\"total\":1202")!=string::npos);
    check("Large graph dependency",request("POST","/api/dependencies",ca,"taskId=1202&dependsOnId=1201").statusCode==201);
    check("Large graph cycle",request("POST","/api/dependencies",ca,"taskId=1201&dependsOnId=1202").statusCode==409);
    check("Large graph order",request("GET","/api/graph",ca).statusCode==200);
    check("Bob unaffected by large import",request("GET","/api/tasks/stats",cb).body.find("\"total\":5")!=string::npos);
    check("Default workspace untouched",taskCount==0);
    cout<<"Auth/Export/Dynamic: "<<passed<<'/'<<total<<'\n';return passed==total?0:1;
}

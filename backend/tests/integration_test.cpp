#include "controllers.h"
#include "importer.h"
#include "graph.h"
#include "router.h"
#include "tasks.h"
#include <iostream>
#include <limits>

using namespace std;

int total=0,passed=0;
void check(const char* label,bool ok){++total;if(ok)++passed;cout<<(ok?"[OK] ":"[FAIL] ")<<label<<'\n';}
HttpRequest request(string method,string path,string body="",string type="application/x-www-form-urlencoded",string query=""){
    HttpRequest req;req.method=method;req.path=path;req.body=body;req.query=query;req.headers["content-type"]=type;return req;
}
int main(){
    Router r;r.add("POST","/api/tasks/import",handleImportTasks);r.add("GET","/api/tasks",handleGetTasks);r.add("GET","/api/tasks/recommendations",handleRecommendations);r.add("GET","/api/dependencies",handleDependencies);r.add("POST","/api/dependencies",handleDependencies);r.add("DELETE","/api/dependencies",handleDependencies);r.addPrefix("DELETE","/api/tasks/",handleDeleteTask);
    auto imp=[&](string body,string type){return r.dispatch(request("POST","/api/tasks/import",body,type));};
    auto get=[&](string query){return r.dispatch(request("GET","/api/tasks","","",query));};
    auto dep=[&](string method,int a,int b){return r.dispatch(request(method,"/api/dependencies","taskId="+to_string(a)+"&dependsOnId="+to_string(b)));};
    auto edges=[&](){return r.dispatch(request("GET","/api/dependencies")).body;};
    auto order=[&](){return r.dispatch(request("GET","/api/tasks/recommendations")).body;};
    auto ids=[&](int a,int b,int c,int d){return "["+getTaskJson(*findTaskById(a))+","+getTaskJson(*findTaskById(b))+","+getTaskJson(*findTaskById(c))+","+getTaskJson(*findTaskById(d))+"]";};
    check("CSV: BOM, CRLF, quotes",imp(u8"\xEF\xBB\xBFname,priority,status,deadline\r\n\"Я, \"\"тест\"\"\",3,false,2026-12-20\r\nAlpha,1,true,\r\n","text/csv").statusCode==201 && taskCount==2 && tasks[0].name==u8"Я, \"тест\"" && tasks[1].status && !tasks[1].deadline);
    check("JSON: escapes and null",imp("[{\"id\":45,\"ownerId\":7,\"name\":\"\\u0410\\u043b\\u044c\\u0444\\u0430\",\"priority\":1,\"deadline\":null},{\"name\":\"Alpha\",\"priority\":2,\"status\":false,\"deadline\":\"2026-12-01\"}]","application/json").statusCode==201 && taskCount==4 && tasks[2].name==u8"Альфа" && tasks[2].id==3 && tasks[2].ownerId==1);
    check("JSON: reject malformed, atomic",imp("[{\"name\":\"valid\",\"priority\":1},{\"name\":\"bad\",\"priority\":9}]","application/json").statusCode==400&&taskCount==4&&nextId==5);
    check("JSON: trailing comma",imp("[{\"name\":\"x\",\"priority\":1},]","application/json").statusCode==400);
    check("JSON: duplicate keys",imp("[{\"name\":\"x\",\"name\":\"y\",\"priority\":1}]","application/json").statusCode==400);
    check("JSON: bad surrogate",imp("[{\"name\":\"\\uD800\",\"priority\":1}]","application/json").statusCode==400);
    check("JSON: type",imp("[{\"name\":\"x\",\"priority\":\"1\"}]","application/json").statusCode==400);
    check("JSON: trailing garbage",imp("[]x","application/json").statusCode==400);
    check("CSV: invalid later row",imp("name,priority\nok,1\nbad,9","text/csv").statusCode==400&&taskCount==4);
    check("CSV: duplicate header",imp("name,name,priority\nx,y,1","text/csv").statusCode==400);
    check("CSV: unmatched quote",imp("name,priority\n\"oops,1","text/csv").statusCode==400);
    check("CSV: missing column",imp("name,priority\nx","text/csv").statusCode==400);
    check("CSV: unsupported MIME",imp("name,priority\nx,1","text/plain").statusCode==415);
    int old=taskCount;taskCount=MAX_TASKS;check("Import capacity",imp("name,priority\nx,1","text/csv").statusCode==409);taskCount=old;
    int id=nextId;nextId=numeric_limits<int>::max();check("Import ID limit",imp("name,priority\nx,1","text/csv").statusCode==409);nextId=id;
    check("Binary exact duplicates",get("q=alpha&searchMode=binary").body=="["+getTaskJson(tasks[1])+","+getTaskJson(tasks[3])+"]" || get("q=alpha&searchMode=binary").body=="["+getTaskJson(tasks[3])+","+getTaskJson(tasks[1])+"]");
    check("Binary Cyrillic",get(u8"q=АЛЬФА&searchMode=binary").body=="["+getTaskJson(tasks[2])+"]");
    check("Binary with filter",get("q=alpha&searchMode=binary&priority=2").body=="["+getTaskJson(tasks[3])+"]");
    check("Binary word inside name",get(u8"q=ТЕСТ&searchMode=binary").body=="["+getTaskJson(tasks[0])+"]");
    check("Binary substring",get(u8"q=ТЕС&searchMode=binary").body==get(u8"q=ТЕС&searchMode=linear").body);
    check("Binary absent",get("q=zzz&searchMode=binary").body=="[]");
    for(string alg:{"quick","insertion","merge"}){
        check((alg+" priority ascending").c_str(),get("sort=priority&algorithm="+alg).body.find("\"priority\":3",get("sort=priority&algorithm="+alg).body.find("\"priority\":2"))!=string::npos);
        check((alg+" name descending UTF8").c_str(),get("sort=name&direction=desc&algorithm="+alg).body==ids(1,3,2,4)||get("sort=name&direction=desc&algorithm="+alg).body==ids(1,3,4,2));
        check((alg+" deadline ascending").c_str(),get("sort=deadline&algorithm="+alg).body==ids(4,1,2,3)||get("sort=deadline&algorithm="+alg).body==ids(4,1,3,2));
    }
    check("Top methods agree",get("top=3&topMethod=bst").body==get("top=3&topMethod=sort").body);
    check("Top N with filter",get("top=1&topMethod=bst&status=false").body=="["+getTaskJson(tasks[2])+"]");
    check("Sort invalid",get("sort=id").statusCode==400);
    check("Top invalid",get("top=0").statusCode==400);
    check("Binary and linear substring English",get("q=lph&searchMode=binary").body==get("q=lph&searchMode=linear").body);
    check("Binary and linear phrase",get(u8"q=Я%2C+%22те&searchMode=binary").body==get(u8"q=Я%2C+%22те&searchMode=linear").body);
    check("Top excludes done and clamps N",get("top=2147483647&topMethod=bst").body=="["+getTaskJson(tasks[2])+","+getTaskJson(tasks[3])+","+getTaskJson(tasks[0])+"]");
    check("Top explicit done empty",get("top=1&status=true").body=="[]");
    for(string alg:{"quick","insertion","merge"}) {
        check((alg+" descending deadline null last").c_str(),get("sort=deadline&direction=desc&algorithm="+alg).body==ids(1,4,2,3)||get("sort=deadline&direction=desc&algorithm="+alg).body==ids(1,4,3,2));
        check((alg+" priority tie ID").c_str(),get("sort=priority&algorithm="+alg).body==ids(2,3,4,1));
    }
    check("Original order intact",tasks[0].id==1&&tasks[1].id==2&&tasks[2].id==3&&tasks[3].id==4);
    check("Graph add",dep("POST",3,1).statusCode==201);
    check("Graph second edge",dep("POST",4,3).statusCode==201);
    check("Graph cycle",dep("POST",1,4).statusCode==409);
    check("Graph self cycle",dep("POST",1,1).statusCode==409);
    check("Graph duplicate",dep("POST",3,1).statusCode==409);
    check("Graph missing task",dep("POST",9,1).statusCode==404);
    check("Graph order",order()=="["+getTaskJson(tasks[0])+","+getTaskJson(tasks[2])+","+getTaskJson(tasks[3])+"]");
    check("Graph transitive edge",dep("POST",4,1).statusCode==201);
    check("Graph delete edge",dep("DELETE",4,1).statusCode==200);
    check("Graph delete task",r.dispatch(request("DELETE","/api/tasks/3")).statusCode==200&&edges()=="[]");
    cout<<"Integration: "<<passed<<'/'<<total<<'\n';return passed==total?0:1;
}

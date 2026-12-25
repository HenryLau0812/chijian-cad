import http from 'node:http';import {readFile} from 'node:fs/promises';
http.createServer(async(req,res)=>{if(req.url!=='/'&&req.url!=='/index.html'){res.writeHead(404);res.end();return}res.setHeader('Content-Type','text/html; charset=utf-8');res.end(await readFile('src/index.html'))}).listen(8080,'127.0.0.1',()=>console.log('http://localhost:8080'));

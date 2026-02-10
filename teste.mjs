import axios from 'axios';

const BASE_URL = 'http://localhost:8080'; // Ajuste para a porta do seu config

async function runTests() {
    console.log("🔍 Iniciando testes no Webserv...\n");

    // Teste 1: GET básico (Espera-se 200 OK)
    try {
        const res = await axios.get(`${BASE_URL}/`);
        console.log(`✅ Teste 1 (GET /): Status ${res.status} - OK`);
    } catch (e) {
        console.log(`❌ Teste 1 falhou: ${e.message}`);
    }

    // Teste 2: Página inexistente (Espera-se 404 Not Found)
    try {
        await axios.get(`${BASE_URL}/pagina-que-nao-existe`);
    } catch (e) {
        if (e.response && e.response.status === 404) {
            console.log(`✅ Teste 2 (404 Error): Recebido 404 conforme esperado.`);
        } else {
            console.log(`❌ Teste 2 falhou: Esperava 404, recebi ${e.response?.status}`);
        }
    }

    // Teste 3: Método não permitido (Ex: POST em local proibido)
    try {
        await axios.post(`${BASE_URL}/index.html`, { data: "teste" });
    } catch (e) {
        console.log(`ℹ️  Teste 3 (POST): Seu servidor respondeu com status ${e.response?.status}`);
    }
}

runTests();
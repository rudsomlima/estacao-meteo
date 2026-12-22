import { LIMITS } from './schema'
import type { StationConfig } from '../types'

export interface Field { key: keyof StationConfig; label: string; hint: string; min: number; max: number; step: number; unit: string; digits?: number }

/** Limites de shared/board-schema.json (os mesmos do servidor e do firmware). */
const F = (key: keyof StationConfig, label: string, hint: string, step: number, unit: string, digits?: number): Field => {
  const [min, max] = LIMITS[key as string]
  return { key, label, hint, min, max, step, unit, digits }
}

/** Os controles de cada parte da configuração. */
export const GROUPS = {
  medicao: [
    F('interval_min', 'Intervalo entre leituras', 'A cada quanto tempo a estação acorda e mede. Mais espaçado economiza bateria.', 1, 'min'),
    F('wind_window_s', 'Janela de medição do vento', 'Tempo contando voltas do rotor em cada leitura. Vale só no modo janela (sem contagem contínua).', 1, 's'),
    F('gust_window_s', 'Janela da rajada', 'Rajada é o maior trecho desse tamanho dentro da janela.', 1, 's'),
    F('samples', 'Amostras de temperatura, umidade e pressão', 'A média reduz ruído.', 1, '×'),
  ],
  envio: [
    F('send_every', 'Enviar a cada', 'Junta várias leituras e envia de uma vez. O Wi-Fi é o maior gasto de energia, então quanto maior, mais economia.', 1, 'leituras'),
    F('urgent_gust_kmh', 'Enviar na hora se a rajada passar de', 'Avisa sem esperar o lote. Zero desliga.', 5, 'km/h'),
    F('idle_every', 'Sem leitura de sensor, dar sinal de vida a cada', 'Para estação sem sensor (ou com o sensor falhando): em vez de ligar o Wi-Fi a cada leitura só para dizer que está viva, espera N leituras. Economiza bateria; o site considera atrasada depois de 2,5 vezes esse tempo.', 1, 'leituras'),
    F('wifi_timeout_s', 'Tempo para conectar ao Wi-Fi', 'Quanto a estação insiste antes de desistir e guardar as leituras para o próximo envio. Pouco demais falha em redes lentas; muito gasta bateria quando a rede some.', 1, 's'),
  ],
  bateria: [
    F('slow_below_v', 'Economizar abaixo de', 'Abaixo dessa tensão a estação espaça as leituras. 0 desativa (estação sem bateria).', 0.01, 'V', 2),
    F('slow_factor', 'Espaçar as leituras por', 'Multiplica o intervalo quando a bateria está baixa.', 1, '×'),
    F('critical_v', 'Hibernar abaixo de', 'Abaixo dessa tensão a estação só dorme por 1 h, para proteger a bateria. 0 desativa (estação sem bateria: o pino solto lê tensão aleatória).', 0.01, 'V', 2),
    F('charge_above_v', 'Considerar "carregando" acima de', 'Com o painel solar dando carga (tensão alta), a estação usa o intervalo curto abaixo. Zero desliga.', 0.05, 'V', 2),
    F('charge_interval_min', 'Intervalo enquanto carrega', 'Sobra energia: pode medir mais vezes.', 1, 'min'),
  ],
  calibracao: [
    F('mm_per_tip', 'Chuva por basculada do tanque', 'Calibre despejando um volume conhecido.', 0.01, 'mm', 2),
    F('k_wind', 'Fator do anemômetro', 'm/s por volta/s do rotor (1 pulso por volta). Calibre com um anemômetro de referência.', 0.01, 'm/s', 2),
    F('wind_offset', 'Vento de partida', 'Somado à velocidade quando o rotor gira: v = partida + fator × voltas/s. Vem da calibração; 0 desliga.', 0.05, 'm/s', 2),
    F('dir_offset', 'Ajuste do norte da biruta', 'Graus lidos quando a biruta aponta para o norte (o modo calibração e teste mostra o valor).', 1, '°'),
    F('temp_offset', 'Correção da temperatura', 'Somada à temperatura medida. Compare com um termômetro de referência no mesmo abrigo por um dia inteiro e use a diferença média. 0 desliga.', 0.1, '°C', 1),
    F('hum_offset', 'Correção da umidade', 'Pontos de umidade relativa somados (o resultado fica entre 0 e 100 %). Compare com um higrômetro de referência. 0 desliga.', 1, '%'),
    F('pres_offset', 'Correção da pressão', 'hPa somados à pressão da estação. Compare com a pressão da estação de um aeroporto ou do INMET próximo, depois de reduzida ao nível da sua estação. 0 desliga.', 0.1, 'hPa', 1),
  ],
  bancada: [
    F('bench_min', 'Modo calibração ao ligar', 'Minutos com uma página local para ver as leituras, achar o norte da biruta e testar os sensores sem cabo. Zero desliga (o botão BOOT e o pedido pelo site continuam funcionando).', 1, 'min'),
  ],
} satisfies Record<string, Field[]>

/** Todos os campos numéricos, em uma lista (usada também pelos testes e pela configuração em massa). */
export const FIELDS: Field[] = Object.values(GROUPS).flat()
